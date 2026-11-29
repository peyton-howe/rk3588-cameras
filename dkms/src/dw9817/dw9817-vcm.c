// SPDX-License-Identifier: GPL-2.0
// Copyright (C) 2018 Intel Corporation
/*
 * Dongwoon DW9817 lens voice coil motor driver, as fitted to the Raspberry
 * Pi Camera Module 3 (IMX708).
 *
 * DW9817 is a bidirectional 10-bit driver, driving up to +/- 100mA.
 * Operationally it is identical to DW9807, except that the idle (zero
 * current) position is the mid-point, not 0.
 *
 * Ported from the Raspberry Pi kernel's dw9807-vcm.c (rpi-6.18.y), which
 * adds the DW9817 variant, VDD regulator sequencing and ramped moves to the
 * mainline driver. This copy only binds "dongwoon,dw9817-vcm" and registers
 * as "dw9817", so it can be loaded next to the in-tree dw9807-vcm.
 *
 * Changes from the Raspberry Pi driver, for boards where the module's power
 * is switched by the sensor (its reset/enable GPIO) rather than by a
 * regulator the VCM can hold on:
 *  - The VDD regulator may be fixed (no enable control). Such a regulator
 *    sends no enable/disable events, so runtime resume/suspend wake and park
 *    the chip themselves when the notifier did not.
 *  - A failed wake (the module is unpowered while the sensor is off) does
 *    not fail runtime resume, so the subdev can still be opened. The wake is
 *    retried on the next focus write.
 *  - Before each focus write the DAC is read back (if the first wake showed
 *    that readback works). If the chip lost power since the last write (it
 *    reads back a value other than the one written), it is woken again and
 *    the lens is ramped from the idle position.
 *  - System sleep uses pm_runtime_force_suspend/resume, so a runtime-
 *    suspended device does not disable its regulator twice.
 *  - A FOCUS_ABSOLUTE set never ramps. As in the Raspberry Pi driver, a
 *    move while the chip is awake is one DAC write: the caller (the libcamera
 *    Af algorithm, maxSlew dioptres a frame) limits the step size. The
 *    ramped moves that a set can start (from idle, on a wake from a focus
 *    write; the first move after a wake in resume) run on a work item, in
 *    DW9817_CTRL_STEPS steps 1 ms apart, towards the latest control value
 *    (a newer set while it runs only changes the target). The Raspberry Pi
 *    driver ramps those in the control set, and this port used to ramp every
 *    move there, which stalled libcamera's frame loop. Runtime suspend and
 *    remove stop the work before the park ramp.
 */

#include <linux/delay.h>
#include <linux/i2c.h>
#include <linux/iopoll.h>
#include <linux/module.h>
#include <linux/pm_runtime.h>
#include <linux/regulator/consumer.h>
#include <linux/workqueue.h>
#include <media/v4l2-ctrls.h>
#include <media/v4l2-device.h>

#define DW9817_MAX_FOCUS_POS	1023
/*
 * This sets the minimum granularity for the focus positions.
 * A value of 1 gives maximum accuracy for a desired focus position.
 */
#define DW9817_FOCUS_STEPS	1
/*
 * This acts as the minimum granularity of lens movement.
 * Keep this value power of 2, so the control steps can be
 * uniformly adjusted for gradual lens movement, with desired
 * number of control steps.
 */
#define DW9817_CTRL_STEPS	16
#define DW9817_CTRL_DELAY_US	1000

#define DW9817_CTL_ADDR		0x02
/*
 * DW9817 separates two registers to control the VCM position.
 * One for MSB value, another is LSB value.
 */
#define DW9817_MSB_ADDR		0x03
#define DW9817_LSB_ADDR		0x04
#define DW9817_STATUS_ADDR	0x05

#define MAX_RETRY		10

#define DW9817_PW_MIN_DELAY_US		100
#define DW9817_PW_DELAY_RANGE_US	10

/* Zero-current lens position, and the initial control value. */
#define DW9817_IDLE_POS		512
#define DW9817_DEFAULT_POS	480

struct dw9817_device {
	struct v4l2_ctrl_handler ctrls_vcm;
	struct v4l2_subdev sd;
	/* Serialises chip access between the control, PM and notifier paths. */
	struct mutex lock;
	u16 current_val;
	u16 idle_pos;
	/* Last DAC value written to the chip, valid while active. */
	u16 dac;
	struct regulator *vdd;
	struct notifier_block notifier;
	bool first;
	/* The chip has been woken (CTL written) and holds dac. */
	bool active;
	/* The DAC registers read back what was written (checked on wake). */
	bool readback;
	bool readback_checked;
	/*
	 * ramp_work moves dac towards current_val in steps; set while it
	 * should run, cleared (under lock) to stop it.
	 */
	struct work_struct ramp_work;
	bool ramping;
};

static inline struct dw9817_device *sd_to_dw9817_vcm(struct v4l2_subdev *subdev)
{
	return container_of(subdev, struct dw9817_device, sd);
}

static int dw9817_read_reg(struct i2c_client *client, u8 reg)
{
	u8 val;
	int ret;

	ret = i2c_master_send(client, &reg, sizeof(reg));
	if (ret < 0)
		return ret;

	ret = i2c_master_recv(client, &val, sizeof(val));
	if (ret < 0)
		return ret;

	return val;
}

static int dw9817_i2c_check(struct i2c_client *client)
{
	int ret = dw9817_read_reg(client, DW9817_STATUS_ADDR);

	if (ret < 0)
		dev_err_ratelimited(&client->dev,
				    "I2C read STATUS fail ret = %d\n", ret);
	return ret;
}

static int dw9817_read_dac(struct i2c_client *client)
{
	int msb, lsb;

	msb = dw9817_read_reg(client, DW9817_MSB_ADDR);
	if (msb < 0)
		return msb;
	lsb = dw9817_read_reg(client, DW9817_LSB_ADDR);
	if (lsb < 0)
		return lsb;

	return ((msb & 0x03) << 8) | lsb;
}

static int dw9817_set_dac(struct dw9817_device *dw9817_dev, u16 data)
{
	struct i2c_client *client = v4l2_get_subdevdata(&dw9817_dev->sd);
	const char tx_data[3] = {
		DW9817_MSB_ADDR, ((data >> 8) & 0x03), (data & 0xff)
	};
	int val, ret;

	/*
	 * According to the datasheet, need to check the bus status before we
	 * write VCM position. This ensure that we really write the value
	 * into the register
	 */
	ret = readx_poll_timeout(dw9817_i2c_check, client, val, val <= 0,
				 DW9817_CTRL_DELAY_US,
				 MAX_RETRY * DW9817_CTRL_DELAY_US);

	if (ret || val < 0) {
		if (ret)
			dev_warn(&client->dev,
				 "Cannot do the write operation because VCM is busy\n");

		return ret ? -EBUSY : val;
	}

	/* Write VCM position to registers */
	ret = i2c_master_send(client, tx_data, sizeof(tx_data));
	if (ret < 0) {
		dev_err_ratelimited(&client->dev,
				    "I2C write MSB fail ret=%d\n", ret);
		return ret;
	}

	dw9817_dev->dac = data;

	return 0;
}

/*
 * The lens position is gradually moved in units of DW9817_CTRL_STEPS,
 * to make the movements smoothly. In all cases, even when "start" and
 * "end" are the same, the lens will be set to the "end" position.
 *
 * (We don't use hardware slew rate control, because it differs widely
 * between otherwise-compatible ICs, and may need lens-specific tuning.)
 */
static int dw9817_ramp(struct dw9817_device *dw9817_dev, int start, int end)
{
	struct i2c_client *client = v4l2_get_subdevdata(&dw9817_dev->sd);
	int step, val, ret;

	if (start < end)
		step = DW9817_CTRL_STEPS;
	else
		step = -DW9817_CTRL_STEPS;

	val = start;
	while (true) {
		val += step;
		if (step * (val - end) >= 0)
			val = end;
		ret = dw9817_set_dac(dw9817_dev, val);
		if (ret)
			dev_err_ratelimited(&client->dev, "%s I2C failure: %d",
					    __func__, ret);
		if (val == end)
			break;
		usleep_range(DW9817_CTRL_DELAY_US, DW9817_CTRL_DELAY_US + 10);
	}

	return ret;
}

/* Called with lock held, once the lens has reached a ramp's target. */
static void dw9817_check_readback(struct dw9817_device *dw9817_dev)
{
	struct i2c_client *client = v4l2_get_subdevdata(&dw9817_dev->sd);

	/*
	 * Reset detection relies on reading the DAC back. Use it only if the
	 * chip returns the value just written.
	 */
	if (dw9817_dev->readback_checked)
		return;

	dw9817_dev->readback_checked = true;
	dw9817_dev->readback = dw9817_read_dac(client) == dw9817_dev->dac;
	dev_info(&client->dev, "DAC readback %s\n",
		 dw9817_dev->readback ? "works" : "unavailable");
}

/* Called with lock held: ramp from dac to current_val on the work item. */
static void dw9817_start_ramp(struct dw9817_device *dw9817_dev)
{
	dw9817_dev->ramping = true;
	queue_work(system_highpri_wq, &dw9817_dev->ramp_work);
}

static void dw9817_ramp_work(struct work_struct *work)
{
	struct dw9817_device *dw9817_dev =
		container_of(work, struct dw9817_device, ramp_work);
	struct i2c_client *client = v4l2_get_subdevdata(&dw9817_dev->sd);
	int end, val, ret;

	while (true) {
		mutex_lock(&dw9817_dev->lock);

		/* Stopped by park, or a reset seen by the control path. */
		if (!dw9817_dev->ramping || !dw9817_dev->active) {
			dw9817_dev->ramping = false;
			mutex_unlock(&dw9817_dev->lock);
			return;
		}

		/* The latest control value is the target. */
		end = dw9817_dev->current_val;
		val = dw9817_dev->dac;
		if (val < end)
			val = min(val + DW9817_CTRL_STEPS, end);
		else
			val = max(val - DW9817_CTRL_STEPS, end);

		ret = dw9817_set_dac(dw9817_dev, val);
		if (ret) {
			/* Wake again on the next focus write. */
			dev_err_ratelimited(&client->dev, "%s I2C failure: %d",
					    __func__, ret);
			dw9817_dev->active = false;
			dw9817_dev->ramping = false;
		} else if (val == end) {
			dw9817_check_readback(dw9817_dev);
			dw9817_dev->ramping = false;
		}

		if (!dw9817_dev->ramping) {
			mutex_unlock(&dw9817_dev->lock);
			return;
		}

		mutex_unlock(&dw9817_dev->lock);
		usleep_range(DW9817_CTRL_DELAY_US, DW9817_CTRL_DELAY_US + 10);
	}
}

/*
 * Called with lock held. Power the chip on and move the lens from the idle
 * position to current_val: here (sync), or on the work item.
 */
static int dw9817_wake(struct dw9817_device *dw9817_dev, bool sync)
{
	struct i2c_client *client = v4l2_get_subdevdata(&dw9817_dev->sd);
	const char tx_data[2] = { DW9817_CTL_ADDR, 0x00 };
	int ret;

	/* Power on */
	ret = i2c_master_send(client, tx_data, sizeof(tx_data));
	if (ret < 0) {
		dev_dbg(&client->dev, "I2C write CTL fail ret = %d\n", ret);
		return ret;
	}

	dw9817_dev->active = true;

	if (!sync) {
		/* The ramp is the first move: the next one is a plain write. */
		dw9817_dev->first = false;
		dw9817_dev->dac = dw9817_dev->idle_pos;
		dw9817_start_ramp(dw9817_dev);
		return 0;
	}

	dw9817_dev->first = true;

	ret = dw9817_ramp(dw9817_dev, dw9817_dev->idle_pos,
			  dw9817_dev->current_val);
	if (ret)
		return ret;

	dw9817_check_readback(dw9817_dev);

	return 0;
}

/* Called with lock held. */
static int dw9817_park(struct dw9817_device *dw9817_dev)
{
	struct i2c_client *client = v4l2_get_subdevdata(&dw9817_dev->sd);
	const char tx_data[2] = { DW9817_CTL_ADDR, 0x01 };
	int ret;

	/* Stops ramp_work at its next step; it writes nothing after this. */
	dw9817_dev->ramping = false;

	if (!dw9817_dev->active)
		return 0;

	dw9817_dev->active = false;

	if (abs(dw9817_dev->dac - dw9817_dev->idle_pos) > DW9817_CTRL_STEPS)
		dw9817_ramp(dw9817_dev, dw9817_dev->dac, dw9817_dev->idle_pos);

	/* Power down */
	ret = i2c_master_send(client, tx_data, sizeof(tx_data));
	if (ret < 0) {
		dev_dbg(&client->dev, "I2C write CTL fail ret = %d\n", ret);
		return ret;
	}

	return 0;
}

static int dw9817_regulator_event(struct notifier_block *nb,
				  unsigned long action, void *data)
{
	struct dw9817_device *dw9817_dev =
		container_of(nb, struct dw9817_device, notifier);

	if (action & REGULATOR_EVENT_ENABLE) {
		/*
		 * Initialisation delay between VDD low->high and the moment
		 * when the i2c command is available.
		 */
		usleep_range(DW9817_PW_MIN_DELAY_US,
			     DW9817_PW_MIN_DELAY_US + DW9817_PW_DELAY_RANGE_US);

		mutex_lock(&dw9817_dev->lock);
		dw9817_wake(dw9817_dev, true);
		mutex_unlock(&dw9817_dev->lock);
	} else if (action & REGULATOR_EVENT_PRE_DISABLE) {
		mutex_lock(&dw9817_dev->lock);
		dw9817_park(dw9817_dev);
		mutex_unlock(&dw9817_dev->lock);
	}

	return 0;
}

static int dw9817_set_ctrl(struct v4l2_ctrl *ctrl)
{
	struct dw9817_device *dev_vcm = container_of(ctrl->handler,
		struct dw9817_device, ctrls_vcm);
	struct i2c_client *client = v4l2_get_subdevdata(&dev_vcm->sd);
	int dac, ret = 0;

	if (ctrl->id != V4L2_CID_FOCUS_ABSOLUTE)
		return -EINVAL;

	/* Not powered (runtime suspended): applied on the next wake. */
	if (pm_runtime_get_if_in_use(&client->dev) <= 0) {
		dev_vcm->current_val = ctrl->val;
		return 0;
	}

	mutex_lock(&dev_vcm->lock);

	/* While ramp_work runs it owns the DAC: the new value is its target. */
	if (dev_vcm->active && dev_vcm->ramping) {
		dev_vcm->current_val = ctrl->val;
		goto out;
	}

	if (dev_vcm->active && dev_vcm->readback) {
		/* A chip that lost power since the last write reads back 0. */
		dac = dw9817_read_dac(client);
		if (dac >= 0 && dac != dev_vcm->dac) {
			dev_dbg(&client->dev,
				"DAC reads %d, wrote %u: chip was reset\n",
				dac, dev_vcm->dac);
			dev_vcm->active = false;
		}
	}

	if (!dev_vcm->active) {
		/* Wake, then ramp from idle to the new value on ramp_work. */
		ret = dw9817_wake(dev_vcm, false);
		if (!ret)
			dev_vcm->current_val = ctrl->val;
		goto out;
	}

	dev_vcm->current_val = ctrl->val;

	if (dev_vcm->first) {
		/*
		 * The first move after a synchronous wake (resume, regulator
		 * enable): ramp, as the Raspberry Pi driver does, on ramp_work.
		 */
		dev_vcm->first = false;
		dw9817_start_ramp(dev_vcm);
	} else {
		/* In-stream move: the caller limits the step (maxSlew). */
		ret = dw9817_set_dac(dev_vcm, ctrl->val);
	}

out:
	mutex_unlock(&dev_vcm->lock);
	pm_runtime_put(&client->dev);

	return ret;
}

static const struct v4l2_ctrl_ops dw9817_vcm_ctrl_ops = {
	.s_ctrl = dw9817_set_ctrl,
};

static int dw9817_open(struct v4l2_subdev *sd, struct v4l2_subdev_fh *fh)
{
	return pm_runtime_resume_and_get(sd->dev);
}

static int dw9817_close(struct v4l2_subdev *sd, struct v4l2_subdev_fh *fh)
{
	pm_runtime_put(sd->dev);

	return 0;
}

static const struct v4l2_subdev_internal_ops dw9817_int_ops = {
	.open = dw9817_open,
	.close = dw9817_close,
};

static const struct v4l2_subdev_ops dw9817_ops = { };

static void dw9817_subdev_cleanup(struct dw9817_device *dw9817_dev)
{
	v4l2_async_unregister_subdev(&dw9817_dev->sd);
	v4l2_ctrl_handler_free(&dw9817_dev->ctrls_vcm);
	media_entity_cleanup(&dw9817_dev->sd.entity);
}

static int dw9817_init_controls(struct dw9817_device *dev_vcm)
{
	struct v4l2_ctrl_handler *hdl = &dev_vcm->ctrls_vcm;
	const struct v4l2_ctrl_ops *ops = &dw9817_vcm_ctrl_ops;
	struct i2c_client *client = v4l2_get_subdevdata(&dev_vcm->sd);

	v4l2_ctrl_handler_init(hdl, 1);

	v4l2_ctrl_new_std(hdl, ops, V4L2_CID_FOCUS_ABSOLUTE,
			  0, DW9817_MAX_FOCUS_POS, DW9817_FOCUS_STEPS,
			  dev_vcm->current_val);

	dev_vcm->sd.ctrl_handler = hdl;
	if (hdl->error) {
		dev_err(&client->dev, "%s fail error: 0x%x\n",
			__func__, hdl->error);
		return hdl->error;
	}

	return 0;
}

static int dw9817_probe(struct i2c_client *client)
{
	struct dw9817_device *dw9817_dev;
	int rval;

	dw9817_dev = devm_kzalloc(&client->dev, sizeof(*dw9817_dev),
				  GFP_KERNEL);
	if (!dw9817_dev)
		return -ENOMEM;

	mutex_init(&dw9817_dev->lock);
	INIT_WORK(&dw9817_dev->ramp_work, dw9817_ramp_work);
	dw9817_dev->idle_pos = DW9817_IDLE_POS;
	dw9817_dev->current_val = DW9817_DEFAULT_POS;
	dw9817_dev->dac = DW9817_IDLE_POS;

	dw9817_dev->vdd = devm_regulator_get_optional(&client->dev, "VDD");
	if (IS_ERR(dw9817_dev->vdd)) {
		if (PTR_ERR(dw9817_dev->vdd) != -ENODEV)
			return dev_err_probe(&client->dev,
					     PTR_ERR(dw9817_dev->vdd),
					     "failed to get VDD regulator\n");

		dw9817_dev->vdd = NULL;
	} else {
		dw9817_dev->notifier.notifier_call = dw9817_regulator_event;

		rval = regulator_register_notifier(dw9817_dev->vdd,
						   &dw9817_dev->notifier);
		if (rval) {
			dev_err(&client->dev,
				"could not register regulator notifier\n");
			return rval;
		}
	}

	v4l2_i2c_subdev_init(&dw9817_dev->sd, client, &dw9817_ops);
	dw9817_dev->sd.flags |= V4L2_SUBDEV_FL_HAS_DEVNODE;
	dw9817_dev->sd.internal_ops = &dw9817_int_ops;

	rval = dw9817_init_controls(dw9817_dev);
	if (rval)
		goto err_cleanup;

	rval = media_entity_pads_init(&dw9817_dev->sd.entity, 0, NULL);
	if (rval < 0)
		goto err_cleanup;

	dw9817_dev->sd.entity.function = MEDIA_ENT_F_LENS;

	rval = v4l2_async_register_subdev(&dw9817_dev->sd);
	if (rval < 0)
		goto err_cleanup;

	/*
	 * Start suspended: the chip is only touched on the first open (or
	 * regulator enable), never at probe, so a module that is unpowered
	 * while the sensor is off still probes.
	 */
	pm_runtime_enable(&client->dev);
	pm_runtime_idle(&client->dev);

	return 0;

err_cleanup:
	v4l2_ctrl_handler_free(&dw9817_dev->ctrls_vcm);
	media_entity_cleanup(&dw9817_dev->sd.entity);
	if (dw9817_dev->vdd)
		regulator_unregister_notifier(dw9817_dev->vdd,
					      &dw9817_dev->notifier);

	return rval;
}

static void dw9817_remove(struct i2c_client *client)
{
	struct v4l2_subdev *sd = i2c_get_clientdata(client);
	struct dw9817_device *dw9817_dev = sd_to_dw9817_vcm(sd);

	pm_runtime_disable(&client->dev);
	if (!pm_runtime_status_suspended(&client->dev)) {
		mutex_lock(&dw9817_dev->lock);
		dw9817_park(dw9817_dev);
		mutex_unlock(&dw9817_dev->lock);
		cancel_work_sync(&dw9817_dev->ramp_work);
		if (dw9817_dev->vdd)
			regulator_disable(dw9817_dev->vdd);
		pm_runtime_set_suspended(&client->dev);
	}

	if (dw9817_dev->vdd)
		regulator_unregister_notifier(dw9817_dev->vdd,
					      &dw9817_dev->notifier);

	/* The subdev is gone: no control set can queue the work again. */
	dw9817_subdev_cleanup(dw9817_dev);
	cancel_work_sync(&dw9817_dev->ramp_work);
	mutex_destroy(&dw9817_dev->lock);
}

/*
 * Ramp the lens back to the idle (zero current) position and power the chip
 * down. With a switchable VDD the regulator's PRE_DISABLE event does this;
 * a fixed VDD sends no event, so it is done here first.
 */
static int __maybe_unused dw9817_vcm_suspend(struct device *dev)
{
	struct i2c_client *client = to_i2c_client(dev);
	struct v4l2_subdev *sd = i2c_get_clientdata(client);
	struct dw9817_device *dw9817_dev = sd_to_dw9817_vcm(sd);

	/*
	 * park stops ramp_work at its next step and ramps from wherever the
	 * lens got to; wait for the work to return before powering down. No
	 * control set queues it again: they need the device in use.
	 */
	mutex_lock(&dw9817_dev->lock);
	dw9817_park(dw9817_dev);
	mutex_unlock(&dw9817_dev->lock);
	cancel_work_sync(&dw9817_dev->ramp_work);

	if (dw9817_dev->vdd)
		return regulator_disable(dw9817_dev->vdd);

	return 0;
}

/*
 * Power the chip up and ramp the lens from idle to the control value. A
 * module that is unpowered right now (its power follows the sensor) does
 * not fail the resume; the next focus write retries the wake.
 */
static int __maybe_unused dw9817_vcm_resume(struct device *dev)
{
	struct i2c_client *client = to_i2c_client(dev);
	struct v4l2_subdev *sd = i2c_get_clientdata(client);
	struct dw9817_device *dw9817_dev = sd_to_dw9817_vcm(sd);
	int ret;

	if (dw9817_dev->vdd) {
		ret = regulator_enable(dw9817_dev->vdd);
		if (ret)
			return ret;
	}

	mutex_lock(&dw9817_dev->lock);
	if (!dw9817_dev->active) {
		usleep_range(DW9817_PW_MIN_DELAY_US,
			     DW9817_PW_MIN_DELAY_US + DW9817_PW_DELAY_RANGE_US);
		ret = dw9817_wake(dw9817_dev, true);
		if (ret)
			dev_dbg(dev, "wake deferred: %d\n", ret);
	}
	mutex_unlock(&dw9817_dev->lock);

	return 0;
}

static const struct of_device_id dw9817_of_table[] = {
	{ .compatible = "dongwoon,dw9817-vcm" },
	{ /* sentinel */ }
};
MODULE_DEVICE_TABLE(of, dw9817_of_table);

static const struct dev_pm_ops dw9817_pm_ops = {
	SET_SYSTEM_SLEEP_PM_OPS(pm_runtime_force_suspend,
				pm_runtime_force_resume)
	SET_RUNTIME_PM_OPS(dw9817_vcm_suspend, dw9817_vcm_resume, NULL)
};

static struct i2c_driver dw9817_i2c_driver = {
	.driver = {
		.name = "dw9817",
		.pm = &dw9817_pm_ops,
		.of_match_table = dw9817_of_table,
	},
	.probe = dw9817_probe,
	.remove = dw9817_remove,
};

module_i2c_driver(dw9817_i2c_driver);

MODULE_AUTHOR("Chiang, Alan");
MODULE_DESCRIPTION("DW9817 VCM driver (Raspberry Pi port)");
MODULE_LICENSE("GPL v2");
