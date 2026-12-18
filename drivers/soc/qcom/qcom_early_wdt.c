// SPDX-License-Identifier: GPL-2.0-only
/*
 * Arm the APSS watchdog at early_initcall, before SMP and long before the
 * msm watchdog driver probes, so that a hard hang early in boot still ends
 * in a bite (reset) instead of a dead device. Bring-up aid: the bootloader
 * leaves the watchdog disabled when it jumps to the kernel.
 *
 * The watchdog counts the 32 kHz sleep clock, which is always on, so no
 * clock or regulator is needed. qcom_wdt_core reprograms the same
 * registers when it probes and takes over petting.
 *
 * qcom_early_wdt=<seconds> sets the bite timeout (at most 31, default 30);
 * 0 leaves the watchdog alone.
 */
#define pr_fmt(fmt) "qcom-early-wdt: " fmt

#include <linux/init.h>
#include <linux/io.h>
#include <linux/kernel.h>
#include <linux/of.h>
#include <linux/of_address.h>

#define WDT0_RST	0x04
#define WDT0_EN		0x08
#define WDT0_BARK_TIME	0x10
#define WDT0_BITE_TIME	0x14
#define WDT_HZ		32765
#define WDT_MAX_SECS	31	/* the time registers are 20 bits wide */

static unsigned int early_wdt_secs = 30;

static int __init early_wdt_param(char *arg)
{
	return kstrtouint(arg, 0, &early_wdt_secs);
}
early_param("qcom_early_wdt", early_wdt_param);

static int __init qcom_early_wdt_init(void)
{
	struct device_node *np;
	void __iomem *base;
	u32 ticks;

	if (!early_wdt_secs)
		return 0;
	np = of_find_compatible_node(NULL, NULL, "qcom,msm-watchdog");
	if (!np || !of_device_is_available(np)) {
		of_node_put(np);
		return 0;
	}
	base = of_iomap(np, 0);
	of_node_put(np);
	if (!base) {
		pr_err("cannot map the watchdog\n");
		return 0;
	}

	ticks = min(early_wdt_secs, (unsigned int)WDT_MAX_SECS) * WDT_HZ;
	writel_relaxed(0, base + WDT0_EN);
	writel_relaxed(1, base + WDT0_RST);
	/* bark (a normal irq, not requested yet) is ignored; the bite resets */
	writel_relaxed(ticks, base + WDT0_BARK_TIME);
	writel_relaxed(ticks, base + WDT0_BITE_TIME);
	writel(1, base + WDT0_EN);
	iounmap(base);

	pr_info("armed, bite in %us unless the watchdog driver takes over\n",
		min(early_wdt_secs, (unsigned int)WDT_MAX_SECS));
	return 0;
}
early_initcall(qcom_early_wdt_init);
