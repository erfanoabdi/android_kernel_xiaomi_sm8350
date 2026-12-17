// SPDX-License-Identifier: GPL-2.0-only
/* Copyright (c) 2019 The Linux Foundation. All rights reserved.
 */

#include <linux/err.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/io.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/module.h>
#include <linux/reboot.h>
#include <linux/pm.h>
#include <linux/of_address.h>
#include <linux/nvmem-consumer.h>
#include <linux/moduleparam.h>
#include <linux/workqueue.h>
#include <linux/fs.h>
#include <linux/delay.h>

struct qcom_reboot_reason {
	struct device *dev;
	struct notifier_block reboot_nb;
	struct notifier_block panic_nb;
	struct nvmem_cell *nvmem_cell;
};

struct poweroff_reason {
	const char *cmd;
	unsigned char pon_reason;
};

static struct poweroff_reason reasons[] = {
	{ "recovery",			0x01 },
	{ "bootloader",			0x02 },
	{ "rtc",			0x03 },
	{ "dm-verity device corrupted",	0x04 },
	{ "dm-verity enforcing",	0x05 },
	{ "keys clear",			0x06 },
	{}
};

#define REASON_BOOTLOADER	1

/*
 * Porting fallbacks (haydn, 5.10 bring-up): the device must never need the
 * keys to be recovered, so
 *  - panic_to_bootloader: a panic reboots into the bootloader (fastboot)
 *    instead of the normal boot slot;
 *  - boot_wd: seconds after which the kernel reboots into the bootloader
 *    unless userspace disarms it by writing 0 to
 *    /sys/module/qcom_reboot_reason/parameters/boot_wd
 *    (qcom_reboot_reason.boot_wd=0 on the cmdline disables it).
 */
static bool panic_to_bootloader = true;
module_param(panic_to_bootloader, bool, 0644);

static int boot_wd = 300;
static bool boot_wd_armed;

static void boot_wd_force(struct timer_list *t)
{
	pr_emerg("qcom-reboot-reason: orderly reboot stuck, forcing restart to bootloader\n");
	emergency_restart();
}
static DEFINE_TIMER(boot_wd_backstop, boot_wd_force);

static void boot_wd_fire(struct work_struct *work)
{
	pr_emerg("qcom-reboot-reason: boot watchdog expired after %ds, rebooting to bootloader\n",
		 boot_wd);
	reboot_mode = REBOOT_WARM;	/* keep DDR, so pstore survives */
#ifndef MODULE
	/*
	 * Userspace may still be writing to userdata; a bare restart left I/O
	 * errors and an aborted ext4 journal. Both calls only queue work, so a
	 * hung filesystem cannot stop the fallback reboot.
	 */
	emergency_sync();
	emergency_remount();
	msleep(3000);
#endif
	/* an orderly restart can hang on a sick system (seen: stuck CPU, blocked probes) */
	mod_timer(&boot_wd_backstop, jiffies + 30 * HZ);
	kernel_restart("bootloader");
}
static DECLARE_DELAYED_WORK(boot_wd_work, boot_wd_fire);

static int boot_wd_set(const char *val, const struct kernel_param *kp)
{
	int ret = param_set_int(val, kp);

	if (ret || !boot_wd_armed)
		return ret;
	if (boot_wd > 0) {
		mod_delayed_work(system_wq, &boot_wd_work, boot_wd * HZ);
		pr_info("qcom-reboot-reason: boot watchdog rearmed: %ds\n", boot_wd);
	} else {
		cancel_delayed_work(&boot_wd_work);
		pr_info("qcom-reboot-reason: boot watchdog disarmed\n");
	}
	return 0;
}

static const struct kernel_param_ops boot_wd_ops = {
	.set = boot_wd_set,
	.get = param_get_int,
};
module_param_cb(boot_wd, &boot_wd_ops, &boot_wd, 0644);

static int qcom_reboot_reason_panic(struct notifier_block *this,
				    unsigned long event, void *ptr)
{
	struct qcom_reboot_reason *reboot = container_of(this,
		struct qcom_reboot_reason, panic_nb);

	if (panic_to_bootloader)
		nvmem_cell_write(reboot->nvmem_cell,
				 &reasons[REASON_BOOTLOADER].pon_reason,
				 sizeof(reasons[REASON_BOOTLOADER].pon_reason));
	return NOTIFY_DONE;
}

static int qcom_reboot_reason_reboot(struct notifier_block *this,
				     unsigned long event, void *ptr)
{
	char *cmd = ptr;
	struct qcom_reboot_reason *reboot = container_of(this,
		struct qcom_reboot_reason, reboot_nb);
	struct poweroff_reason *reason;

	if (!cmd)
		return NOTIFY_OK;
	for (reason = reasons; reason->cmd; reason++) {
		if (!strcmp(cmd, reason->cmd)) {
			nvmem_cell_write(reboot->nvmem_cell,
					 &reason->pon_reason,
					 sizeof(reason->pon_reason));
			break;
		}
	}

	return NOTIFY_OK;
}

static int qcom_reboot_reason_probe(struct platform_device *pdev)
{
	struct qcom_reboot_reason *reboot;

	reboot = devm_kzalloc(&pdev->dev, sizeof(*reboot), GFP_KERNEL);
	if (!reboot)
		return -ENOMEM;

	reboot->dev = &pdev->dev;

	reboot->nvmem_cell = nvmem_cell_get(reboot->dev, "restart_reason");

	if (IS_ERR(reboot->nvmem_cell))
		return PTR_ERR(reboot->nvmem_cell);

	reboot->reboot_nb.notifier_call = qcom_reboot_reason_reboot;
	reboot->reboot_nb.priority = 255;
	register_reboot_notifier(&reboot->reboot_nb);

	reboot->panic_nb.notifier_call = qcom_reboot_reason_panic;
	reboot->panic_nb.priority = INT_MAX;
	atomic_notifier_chain_register(&panic_notifier_list, &reboot->panic_nb);

	platform_set_drvdata(pdev, reboot);

	boot_wd_armed = true;
	if (boot_wd > 0) {
		schedule_delayed_work(&boot_wd_work, boot_wd * HZ);
		pr_info("qcom-reboot-reason: boot watchdog armed: %ds\n", boot_wd);
	}

	return 0;
}

static int qcom_reboot_reason_remove(struct platform_device *pdev)
{
	struct qcom_reboot_reason *reboot = platform_get_drvdata(pdev);

	cancel_delayed_work_sync(&boot_wd_work);
	atomic_notifier_chain_unregister(&panic_notifier_list, &reboot->panic_nb);
	unregister_reboot_notifier(&reboot->reboot_nb);

	return 0;
}

static const struct of_device_id of_qcom_reboot_reason_match[] = {
	{ .compatible = "qcom,reboot-reason", },
	{},
};
MODULE_DEVICE_TABLE(of, of_qcom_reboot_reason_match);

static struct platform_driver qcom_reboot_reason_driver = {
	.probe = qcom_reboot_reason_probe,
	.remove = qcom_reboot_reason_remove,
	.driver = {
		.name = "qcom-reboot-reason",
		.of_match_table = of_match_ptr(of_qcom_reboot_reason_match),
	},
};

module_platform_driver(qcom_reboot_reason_driver);

MODULE_DESCRIPTION("MSM Reboot Reason Driver");
MODULE_LICENSE("GPL v2");
