# haydn (SM8350 / Mi 11i) on an UNMODIFIED android12-5.10 GKI

Branch `haydn-5.10-gki-modules` = pristine android12-5.10 (5.10.272, f7ed78273f68) + vendor-only paths of haydn-5.10-tip.
Nothing here has been booted. All statements are link/compile-level.

## Build
    ./build-gki.sh                                   # reference GKI Image + KMI-trimmed exports (clang-19, LTO full, CFI)
    SKIP_TP="audio display" ./build-vendor.sh modules dtbs   # vendor modules + DTBs (OUT=out-vendorB)
    python3 -I check-ko.py out-gki/vmlinux.symvers out-vendorB report.txt   # missing-from-KMI / CRC report per .ko
    ./builtin-diff.sh out-gki out-vendorB            # built-in objects vendor build adds to / drops from GKI (must be empty)
    ./mk-gki-test.sh                                 # header-v2 test image: GKI Image + our DTBs + module ramdisk overlay (fastboot boot only)
`GKI_IMAGE=<real google Image>` and `GKI_SCMVERSION=<suffix of that kernel's uname -r after 5.10.NNN>` must be set together
(vermagic has to equal the target kernel's `uname -r`, and the Image must be android12-5.10 KMI generation 9).

## Table: what happened to each change
| Change (commit) | Where it lands now | Status |
|---|---|---|
| Qualcomm SoC drivers `=y` in haydn_GKI.config (ARM_SMMU, COMMON_CLK_QCOM, MSM_GCC_LAHAINA, PINCTRL_*, QCOM_SCM/SMEM/RPMH/RPMHPD/COMMAND_DB/PDC, INTERCONNECT_*, SCSI_UFS_QCOM, PHY_QCOM_UFS*, SPMI_*, REGMAP_*, USB_DWC3_MSM, QCOM_WDT/SOC_WATCHDOG, ...: 54 tristates) | `.ko` via `arch/arm64/configs/vendor/haydn_gkimod.config`, loaded from vendor_boot (CLO modules.list.msm.lahaina order) | (b) done, builds, 0 KMI-missing, 0 CRC mismatch |
| ION core (`CONFIG_ION` bool, drivers/staging/android/ion) | `ion_core.ko` (tristate, module_init, local `plist_add` copy because plist_add is not in KMI) | (b) done |
| `kernel/relay.c` (`CONFIG_RELAY`, needed by qcacld wlan) | `relay.ko`; splice_read dropped (generic_pipe_buf_*/splice_to_pipe not in KMI); no CPU-hotplug re-prepare (core cpuhp table has no relay entry) | (b) done, behaviour reduced (no splice) |
| `arch/arm64/kernel/perf_trace_user.c` (QC, built-in) | `qcom_perf_trace_user.ko` (drivers/soc/qcom) | (b) done |
| `techpack/stub` empty built-in object | removed from Kbuild | done |
| 8947051b drm: drm_display_mode.{private_flags,private,vrefresh}, drm_dsc_config.dsc_panel_id, DRM_FORMAT_MOD_QCOM_*, DRM_MODE_FLAG_{SEAMLESS,SUPPORTS_*,VID/CMD_MODE_PANEL}, DRM_MODE_FB_SECURE | dropped | **(c) BLOCKER** structs of built-in DRM core cannot grow: techpack/display uses `mode->private_flags` ~296x, `vrefresh` 21x, `private` 2x, `dsc_panel_id` 14x (18 files, error survey capped by -ferror-limit). Constants are trivially vendor-header-able. Needs a `struct msm_display_mode` wrapper port of techpack/display (QC 5.10 display-drivers do this; ~/k510/clo/display-510 tip targets a newer kernel API: needs `linux/stdarg.h`, not a drop-in). No KMI symbol fixes this. |
| f13e9552 ASoC: `snd_soc_pcm_stream.aif_name`, `snd_soc_dai_link.no_host_mode`, `snd_pcm_substream.hw_no_buffer`, soc-pcm hostless; 3b16d1ff soc-pcm trusts dpcm_playback/capture | dropped | **(c) BLOCKER** techpack/audio: `aif_name` 58 sites (39 designated initializers), `SND_SOC_DAI_LINK_NO_HOST` 19+. Needs a rewrite of the DAI/dai_link tables to 5.10 semantics (stream_name based AIF widgets, no_pcm/dpcm instead of no_host_mode) or QC's 5.10 audio-kernel; +KMI check afterwards (snd_* CRCs were mismatching in the old build: 47 symbols) |
| ee02f76e thermal: Xiaomi `thermal_message` device + `cpu_limits` (thermal_core/sysfs/cpufreq_cooling/cpu_cooling.h) | `mi_thermal_interface.ko` now owns the device (class borrowed from a registered tz: `tz->device.class`), `cpu_limits` via a `freq_qos` MAX request | (b) done, behaviour differs from cooling-device based cap (untested); needs KMI freq_qos_*/cpufreq_cpu_get/thermal_zone_get_zone_by_name: present |
| 932eb149 thermal: honour msm-5.4 THERMAL_MAX_LIMIT offsets when binding cooling maps (thermal_core.c, thermal.h) | dropped | (c) not movable to a module. Replace with DT cooling-map min/max rewrite, or a thermal vendor hook if GKI has one (not checked). Affects throttling correctness, not boot. |
| de1d11de power_supply: QUICK_CHARGE_TYPE, TX_ADAPTER, SIGNAL_STRENGTH, REVERSE_CHG_MODE props (+enums, sysfs table) | `quick_charge_type` = psy sysfs attribute (`power_supply_config.attr_grp`) in qti_battery_charger_main.ko; the other three were unused (TX_ADAPTER only under CONFIG_MI_WIRELESS) and are dropped | (b) done; sysfs file name kept (`quick_charge_type`), value semantics unchanged |
| 65076440 power_supply type text for HVDCP/FLOAT | dropped | (c) cosmetic: usb psy `type` prints core's table text; userspace parsing of "USB_HVDCP*" strings would see another value |
| 333f9dde msm_geni_serial: TIOCPMGET/PUT/ACT in uapi ioctls.h | `include/linux/haydn-gki-compat.h` (module-only `-include`), same numbers 0x544D-F | (b) done |
| apparmor SO_PEERSEC / peer label commits (58f4130d, e024dd12) | dropped | Halium/UT only; Android GKI has no AppArmor; UT port cannot use pure GKI |
| usb_gadget_autopm_*, usb_func_wakeup (CLO usb/gadget.h) | `include/linux/usb/haydn-gadget-compat.h`, included by f_gsi/f_cdev/f_qdss; func_wakeup returns -EOPNOTSUPP (CLO config also had it off) | (b) done |
| `of_fdt_get_ddrtype`, `DMA_ATTR_*` reached through CLO's linux/of.h and dma-mapping.h | explicit `#include <soc/qcom/of_common.h>` / `<linux/qcom-dma-mapping.h>` in 13 vendor files | (b) done (fix-includes.py) |
| CLO-inherited core edits: regulator/core.c (extra range check), regulator/fixed.c (QTI_FIXED_REGULATOR, ifdef not set), ufshcd.c (refclk freq==0 -> clk_round_rate fallback), usb udc/composite func_wakeup (config off), swiotlb NONLINEAR (config off), dma/coherent, rtmutex, rcu/update | dropped (pristine GKI) | (c) only the ufshcd refclk fallback can change behaviour (UFS refclk read as 0): must be handled in ufs_qcom.ko if UFS probe misbehaves; rest are config-off or diagnostics |
| `mi_disp_register_client/unregister_client/notifier_call_chain` (Xiaomi notifier chain, lived inside msm_drm) | `mi_disp_notifier.ko` (drivers/misc, `CONFIG_MI_DISP_NOTIFIER=m`) | (b) done; without it mi_thermal_interface, qti_battery_charger_main and focaltech_touch could not load once msm_drm is absent (first version of this branch had them unresolved: MODPOST_WARN hid it; check-ko.py now also reads ELF undefined symbols) |
| ION `ion_buffer_prep_noncached()` cache maintenance (`arch_dma_prep_coherent`, not in KMI) and `ptr_to_hashval` (trace only) | trace: `hash_long`; prep_noncached: **stubbed with WARN_ONCE** | (d) needs KMI symbol (`arch_dma_prep_coherent`) or a dma_sync_* rewrite; only the legacy `ion_sys_heap` calls it, msm_ion_heaps does not |
| CFG80211/MAC80211 + options (CRDA, INTERNAL_REGDB, NL80211_TESTMODE, MINSTREL...) | GKI .272 has **no** cfg80211/mac80211 at all (`# CONFIG_CFG80211 is not set`); vendor builds cfg80211.ko/mac80211.ko itself | (b) done. Only core references: net/core/net-sysfs.c (`/sys/class/net/*/wireless`) disappears; no layout impact (grep of GKI-compiled files for each differing option: scripts/haydn-gki/cfg-vs-core-grep.txt) |
| `CONFIG_U_SERIAL_CONSOLE=y` (gadget serial console) | pinned to GKI value (off): u_serial.h/u_serial.c are GKI-compiled | done; ACM/serial gadget console on the phone is not available through this option |
| dropped arch/arm64 (cpu_errata, cputype, tlbflush, kvm tlb), hid, l2tp, f2fs xattr, rfcomm, ipv6 exthdrs, sound/usb, virtio_ring, dm-bow, cifs... | pristine GKI .272 | n/a: upstream LTS deltas between CLO .257 and GKI .272 (erratum 4118414 exists in GKI Kconfig too) |
| MIUS_PROXIMITY `#ifdef` vs `=m` (audio) | `IS_ENABLED()` | done |
| `CONFIG_LOCALVERSION="-gki"`, top Makefile (tip had 5.10.257 + cc-wrapper + CLANG_TRIPLE) | GKI Makefile + techpack/ + module-only compat include; LOCALVERSION="" ; `.scmversion` pins `uname -r` | done; vermagic == Image release |
| DTS / dtbo (arch/arm64/boot/dts/vendor/qcom) | unchanged, DTBs from the same sources | n/a (no GKI dependency) |

## Needs KMI symbol additions
- 318 non-audio/non-display modules: none (checked against the union of android/abi_gki_aarch64* lists, exports trimmed like Google's release build).
- Audio (not buildable yet, so only known from the QC-style build, report-A): `snd_timer_interrupt` (platform_dlkm) is not in the KMI -> KMI request or remove the call.
- Resolved in this branch without KMI additions: ion_* / relay_* (now modules), `thermal_class`/`thermal_message_dev` (class borrowed from a tz), `v4l2_ctrl_get_name` (debug print removed),
  `snd_card_free_when_closed` (u_audio is built-in again, as in gki_defconfig), `plist_add`, `splice_to_pipe`, `generic_pipe_buf_*` (local copy / feature dropped).
- Not verified: CRC/ABI equivalence with a Google *release* boot.img (built with clang r416183b; mine with clang 19.1.7, same source). The prebuilt in kernel/prebuilts/5.10/arm64 is android13-5.10 (5.10.107, KMI gen 4) and is NOT compatible with this tree.
