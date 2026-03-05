/*
 * Copyright (C) 2008 Google, Inc.
 * Author: Nick Pelly <npelly@google.com>
 *
 * This software is licensed under the terms of the GNU General Public
 * License version 2, as published by the Free Software Foundation, and
 * may be copied, distributed, and modified under those terms.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 */

/* Control bluetooth power for trout platform */
/* BT on/off */

#include <linux/platform_device.h>
#include <linux/module.h>
#include <linux/device.h>
#include <linux/rfkill.h>
#include <linux/delay.h>

#include <asm/gpio.h>
#include <mach/hardware.h>

#include "../devices.h"

extern int bcm4325_set_core_power(unsigned bcm_core, unsigned pow_on);
#define BCM4325_BT 0

int btsleep_start(void);
void btsleep_stop(void);
void rfkill_switch_all(enum rfkill_type type, enum rfkill_state state);

static struct rfkill *bt_rfk;
static const char bt_name[] = "bcm4325_bt_reset";		// how to? -> It needs to be edited

/* /sys/class/rfkill/rfkill0/state */
static int bluetooth_set_power(void *data, enum rfkill_state state)
{
	switch (state) 
	{
	/* write 1 to state node */
	case RFKILL_STATE_UNBLOCKED:  // write 1 to power-up

		btsleep_start();
		bcm4325_set_core_power(BCM4325_BT, 1);
		break;

	/* write 0 to state node */
	case RFKILL_STATE_SOFT_BLOCKED:  // write 0 to power-off

		bcm4325_set_core_power(BCM4325_BT, 0);
		btsleep_stop();
		break;
        
	default:
		printk(KERN_ERR "bad bluetooth rfkill state %d\n", state);
	}
	return 0;
}

static int behold2_rfkill_probe(struct platform_device *pdev)
{
	int rc = 0;
	enum rfkill_state default_state = RFKILL_STATE_SOFT_BLOCKED;  /* off */

	/* default to bluetooth off */
	rfkill_set_default(RFKILL_TYPE_BLUETOOTH, default_state);
	bluetooth_set_power(NULL, default_state);

	bt_rfk = rfkill_allocate(&pdev->dev, RFKILL_TYPE_BLUETOOTH);
	if (!bt_rfk)
		return -ENOMEM;

	bt_rfk->name = bt_name;
	bt_rfk->state = default_state;
	/* userspace cannot take exclusive control */
	bt_rfk->user_claim_unsupported = 1;
	bt_rfk->user_claim = 0;
	bt_rfk->data = NULL;  // user data
	bt_rfk->toggle_radio = bluetooth_set_power;

	rc = rfkill_register(bt_rfk);

	if (rc)
		rfkill_free(bt_rfk);
	return rc;
}

static int behold2_rfkill_remove(struct platform_device *dev)
{
	rfkill_unregister(bt_rfk);
	rfkill_free(bt_rfk);

	return 0;
}

static struct platform_driver behold2_rfkill_driver = {
	.probe = behold2_rfkill_probe,
	.remove = behold2_rfkill_remove,
	.driver = {
		.name = "behold2_rfkill",
		.owner = THIS_MODULE,
	},
};

static int __init behold2_rfkill_init(void)
{
	return platform_driver_register(&behold2_rfkill_driver);
}

static void __exit behold2_rfkill_exit(void)
{
	platform_driver_unregister(&behold2_rfkill_driver);
}

module_init(behold2_rfkill_init);
module_exit(behold2_rfkill_exit);
MODULE_DESCRIPTION("behold2 rfkill");
MODULE_AUTHOR("Nick Pelly <npelly@google.com>");
MODULE_LICENSE("GPL");
