# Qualcomm GKI-era replacements for fields missing in GKI android12-5.10 (research notes)

Scope: research only. `~/gki-port/vendor` untouched. Sources (public, CodeLinaro, shallow clones in this dir):
- `disp510/` = display-drivers branch `display-kernel.lnx.5.10.r11-rel` @ ac17a22157f5 (2025-02-05) — has gki_waipiodisp.conf, gki_lahainadisp.conf
- `disp515/` = `display-kernel.lnx.5.15.1.r84-rel` @ a24854d33d12 (kalama, gki_kalamadisp.conf)
- `hist/` = `display-kernel.lnx.5.10.r2-rel` with 1500-commit history (for commit ids)
- audio: `aud515/` = audio-kernel `audio-kernel.lnx.5.15.r81-rel` @ bdbcc1c7a09f, `aud60/` = `audio-kernel.lnx.6.0.r67-rel` @ 67eab48, `aud50/` = `audio-drivers.lnx.5.0.r84-rel`, `ah/` = aud60 w/ history, `aud31/`
- repo URLs: https://git.codelinaro.org/clo/la/platform/vendor/opensource/display-drivers.git , .../audio-kernel.git
- GKI tree: `~/gki-port/gki-a12` (android12-5.10 .272). "Our tree" original = `~/gki-port/haydn/techpack/{display,audio}` (msm-5.10 CLO, uses downstream core patches); `~/gki-port/vendor/techpack` is the other agent's in-progress port (already has msm_mode_ext.h hskew hack, dsi_priv_tbl, msm-dai-aif.h, container_of dsc_panel_id).

## 0. Headline findings
1. **GKI has NO vendor-data hook for any of these structs.** `include/drm/drm_modes.h`, `drm_dsc.h`, `include/sound/{soc,soc-dai,pcm}.h` contain only `ANDROID_KABI_RESERVE` (no ANDROID_VENDOR_DATA/OEM_DATA). Only vendor hooks near this area: `android_vh_snd_soc_card_get_comp_chain` (sound.h), `android_vh_snd_compr_use_pause_in_drain` — irrelevant. So Qualcomm did NOT use OEM data; they removed the dependency in the driver.
2. **Display**: Qualcomm moved to wrapper `struct msm_display_mode` stored in `sde_connector_state` (commit d00d4813, 2020-11-24, first in display-kernel.lnx.5.10) and to `drm_mode_vrefresh()` (commit 08358fd8, 2021-01-12). The other agent's `hskew`-packing is a hack that avoids touching the commit path; Qualcomm's is the clean design (details + tradeoffs below).
3. **Audio**: `aif_name` -> Qualcomm keeps a local stream_name->aif_name table in each DAI driver (commit a0ab3762 "Upgrade ELITE audio driver for k5.15", 2022-03-31, audio-kernel). **`no_host_mode`/`hw_no_buffer`: NOT FOUND replaced in any public Qualcomm tree** — newest public lahaina/kona/bengal/holi machine drivers (aud60, aud50) still use `.no_host_mode = SND_SOC_DAI_LINK_NO_HOST` (they target a Qualcomm kernel that carries that core patch). waipio/kalama audio lives in the `audioreach-driver` repo, which is not publicly readable (git asks for credentials). So the hostless recipe below is OUR design (derived from what the downstream core patch did in `haydn/sound/soc/soc-pcm.c` + `sound/core/pcm_native.c`), not a Qualcomm one.

## 1. drm_display_mode.private / private_flags  (display)
Old usage (haydn orig, `~/gki-port/haydn/techpack/display/msm`): `dsi/dsi_drm.c:60` (`drm_mode->private`), `:121` (`drm_mode->private = priv_info`), `:126-136` (`private_flags |= MSM_MODE_FLAG_*`), `:401-402` (default_priv_info, flags=0), `msm_kms.h:219-252` (is_mode_seamless_* read mode->private_flags), `sde/sde_encoder.c:1053,1057,2163,2170`.

Qualcomm replacement (`disp510/msm/msm_drv.h:341-350`):
```c
struct msm_display_mode { struct drm_display_mode *base; u32 private_flags; u32 *private; };
```
- Stored by value in `struct sde_connector_state { ... struct msm_display_mode msm_mode; }` (`sde_connector.h:697`).
- `.base` set in `sde_encoder_virt_atomic_check` via `sde_connector_set_msm_mode(conn_state, adj_mode)` (`sde_connector.c:474`, caller `sde_encoder.c:1236`).
- `.private_flags/.private` filled by `dsi_convert_to_msm_mode()` (`dsi/dsi_drm.c:148-175`), called at the end of `dsi_bridge_mode_fixup()` (`:557`: `dsi_convert_to_msm_mode(&dsi_mode, &conn_state->msm_mode)`); `private` = `dsi_mode->priv_info` (found by dsi_display_find_mode on the mode in mode_fixup). On mode_fixup entry they call `msm_parse_mode_priv_info(&conn_state->msm_mode, &dsi_mode)` (`dsi_drm.c:68`) and in `dsi_conn_mode_valid` (from conn_state of connector->state) to re-attach priv_info to the dsi_display_mode.
- Readers get the wrapper through `kms->funcs->get_msm_mode(conn_state)` (`msm_kms.h:75`, `sde_kms_get_msm_mode` sde_kms.c:3887; `sde_crtc_get_msm_mode(crtc_state)` sde_crtc.c:514, `msm_atomic.c:69-135,407-435`); `msm_kms.h` helpers now take `struct msm_display_mode *` (`msm_is_mode_seamless_dms(mode)`, etc., lines 219-252).
- Also: `DRM_MODE_FLAG_SEAMLESS` (uapi bit 31, rejected by GKI drm_mode_convert_umode) moved to private_flags: commit dee5134f (2020-11-04) "add private mode_seamless flag" (+ `MSM_MODE_FLAG_SEAMLESS_POMS_VID/CMD`, `FSC_MODE` later). Custom DSI flags removal for GKI: c3c68347 (2020-12-14).
- Full diffs saved: `msm_mode-wrapper-d00d4813.diff` (1199 lines, 12 files), `remove-custom-flags-c3c68347.diff`. They do NOT `git apply` to haydn (24 failed hunks: header/Xiaomi drift) -> use as reference.

Minimal recipe for SM8350 (what Qualcomm did, scaled down): (1) add the struct to msm_drv.h; (2) add `struct msm_display_mode msm_mode;` to sde_connector_state; (3) in `dsi_bridge_mode_fixup` call `dsi_convert_to_msm_mode(&dsi_mode, &conn_state->msm_mode)` where haydn today writes `adjusted_mode->private*`; (4) in sde_encoder_virt_atomic_check call `sde_connector_set_msm_mode()`; (5) change all `msm_is_mode_*(const struct drm_display_mode*)` helpers and the 4 sde_encoder.c users to take the wrapper (get via `sde_connector_state->msm_mode` of the encoder's connector state / `sde_crtc_get_msm_mode`). Cost: ~12 files, the exact scope of d00d4813. 
Trade-off vs the vendor tree's current approach (flags packed in `hskew`, priv_info in a (h,v,clk,fps)-keyed table): the hack is much smaller but (a) hskew is user-visible via MODE_ID blobs (round-trips through userspace; any panel with hskew!=0 breaks), (b) the priv table collides for two displays with identical timings. If the hack works on device, keep it; do the wrapper only if those bite.

## 2. drm_display_mode.vrefresh  (display)
Old usage in haydn: `dsi/dsi_drm.c:55,118,151,533`; `dsi/dsi_display.c:6498`; `dp/dp_drm.c:44,450,745`; `dp/dp_display.c:3178`; `dp/dp_mst_drm.c:1065`; `dp/dp_panel.c:3037`; `sde/sde_encoder.c:1058,4318`; `sde_encoder_phys_cmd.c:919,1025-1054`; `sde_encoder_phys_vid.c:337,476`.
Qualcomm: commit **08358fd8** (2021-01-12, "disp: msm: remove use of drm_display_mode vrefresh", Change-Id Ie972a2e1) — saved as `vrefresh-08358fd8.diff` (no clean apply on haydn, 16 failed hunks, mostly copyright-line context). Rules it applies:
- every read `X->vrefresh` / `X.vrefresh` -> `drm_mode_vrefresh(&X)` (exported by GKI; it derives from clock/htotal/vtotal);
- writes `drm_mode->vrefresh = fps` are deleted and instead `drm_mode->clock = htotal * vtotal * fps / 1000` (so derived vrefresh == real fps) — `dsi_convert_to_drm_mode`:
  `drm_mode->clock = drm_mode->htotal * drm_mode->vtotal * dsi_mode->timing.refresh_rate; drm_mode->clock /= 1000;`
  and the mode name uses `dsi_mode->pixel_clk_khz` (real pixel clock) instead of drm_mode->clock;
- `convert_to_dsi_mode` no longer copies `pixel_clk_khz = drm_mode->clock` (dsi side looks the full dsi_mode up from its cache); `dsi_drm_find_bit_clk_rate()` replaced by `dsi_mode->timing.clk_rate_hz`;
- DP: `dp_drm.c: drm_mode->vrefresh = ...` dropped (clock already consistent); `dp_connector_mode_valid` removes its own `mode->vrefresh = drm_mode_vrefresh(mode)`.
Recipe: sed `s/\b(\w+(\.|->\w+\.)?)->vrefresh/drm_mode_vrefresh(\1)/` on READS only (grep list above), delete the 4 writes, apply the clock formula in dsi_convert_to_drm_mode. CAVEAT: the formula changes drm_mode->clock for DSC/compressed panels, so any code comparing `drm_mode->clock` to `dsi_mode->pixel_clk_khz` (e.g. dsi_drm_find_bit_clk_rate, dsi_display_find_mode) needs the 08358fd8 follow-ups. Haydn/our 120/144 Hz fps values round-trip exactly with drm_mode_vrefresh (rounding formula) — not checked per-panel.

## 3. drm_dsc_config.dsc_panel_id  (display, Xiaomi-only)
Old: `haydn .../dsi/dsi_panel.c:2814-2819` (`priv_info->dsc.config.dsc_panel_id`, DT "mi,mdss-dsc-panel-id"), read in `sde_dsc_helper.c:335,342` (`dsc->dsc_panel_id`); field was added by Xiaomi to `include/drm/drm_dsc.h:252`.
Qualcomm: no equivalent (it is a Xiaomi addition; grep over disp510/disp515 = empty). But Qualcomm already embeds the GKI struct inside its own: `struct msm_display_dsc_info { struct drm_dsc_config config; ... }` (`disp510/msm/msm_drv.h:443-444`; same in haydn). Recipe (already what vendor tree did, `sde_dsc_helper.c:11` in vendor): add `u64 dsc_panel_id;` to `struct msm_display_dsc_info`; dsi_panel.c writes `priv_info->dsc.dsc_panel_id`; in sde_dsc_helper.c `#define DSC_PANEL_ID(dsc) (container_of(dsc, struct msm_display_dsc_info, config)->dsc_panel_id)`. Valid only while every drm_dsc_config reaching those helpers is the `.config` member of a msm_display_dsc_info (true in haydn: callers pass `&info->config`).

## 4. snd_soc_pcm_stream.aif_name  (audio)
Old (haydn): 196x `.aif_name = "MM_DL1"` in `asoc/msm-dai-fe.c:89..`, 272x msm-dai-q6-v2.c, 8x msm-dai-q6-hdmi-v2.c, 12x msm-dai-stub-v2.c; users `dai->driver->playback.aif_name` (msm-dai-fe.c:53-68 etc.); field defined by downstream patch `haydn/include/sound/soc.h:721`. (swr-dmic.c `aif_name_list` is a local array — fine.)
Qualcomm (audio-kernel commit a0ab3762 2022-03-31; see `aud515/asoc/msm-dai-fe.c:41-247`, `aud60/asoc/msm-dai-q6-v2.c:1190-1520`): drop the field from the initializers and keep a per-file table
```c
struct fe_dai_stream_aif_name { const char *stream_name; const char *aif_name; };
static struct fe_dai_stream_aif_name fe_dai_stream_aif_names[] = { {"MultiMedia1 Playback","MM_DL1"}, ... };
static const char *fe_dai_get_aifname(const char *stream_name);   /* strcmp loop */
```
and in `*_probe`: `aif_name = fe_dai_get_aifname(dai->driver->playback.stream_name); if (aif_name) { intercon.sink = aif_name; ... }` (same for capture, q6-v2 `msm_dai_q6_dai_get_aifname`). Lookup key is stream_name only: if two DAIs share a stream_name with different aif_name (possible in q6-v2/stub-v2) this collides; the vendor tree's `msm_aif_lookup(dai_name, stream_name, dir)` in `msm-dai-aif.h` is a safer superset — keep it. Mechanical conversion is scriptable (regex over `.stream_name = "X", ... .aif_name = "Y"` pairs) — the other agent already did it; I did not duplicate.

## 5. snd_soc_dai_link.no_host_mode + snd_pcm_substream.hw_no_buffer  (audio) — OUR recipe, no Qualcomm precedent found
Downstream core patch effect (haydn `sound/soc/soc-pcm.c:695-733,2882-2887`, `sound/core/pcm_native.c:1415`): (a) at open, if no_host: `snd_soc_set_runtime_hwparams(substream, &no_host_hardware)` BEFORE component open (so components may override); (b) `hw_no_buffer=1` so SNDRV_PCM_IOCTL_START on a playback stream with an empty buffer is not rejected with -EPIPE.
GKI equivalents without core changes:
- (a) dai_link `.ops->startup` runs AFTER components' open (soc-pcm.c:714-718); so only apply default hw if component left `runtime->hw.buffer_bytes_max == 0` (runtime is zeroed at open) — preserves "component wins".
- (b) `snd_pcm_playback_data()` (GKI pcm.h:825) returns 1 when `stop_threshold >= boundary` -> START passes. Set `runtime->stop_threshold = runtime->boundary` in `.ops->prepare` (soc_pcm_prepare -> snd_soc_link_prepare soc-pcm.c:816; FE path dpcm_fe_dai_prepare calls soc_pcm_prepare). hw_params resets stop_threshold (pcm_native.c:803) but sw_params/prepare come after in tinyalsa order. Risk: a HAL that calls sw_params AFTER prepare re-arms the check; fallback is userspace stop_threshold = boundary (tinyalsa `config.stop_threshold`). UNTESTED on device/compiler.
Patches (both syntax-checked only by `git apply --check`; NOT compiled — no build allowed):
- `hostless-no_host_mode-lahaina.patch` — against haydn ORIGINAL `techpack/audio/asoc/lahaina.c` (paths `asoc/lahaina.c`, `-p1`): adds `msm_hostless_ops` and turns 25 FE `.no_host_mode` into `.ops = &msm_hostless_ops`; on 3 BE links that already have `.ops = &msm_cdc_dma_be_ops` the line is simply dropped (BE links never ran the no_host path).
- `hostless-vendor-lahaina.patch` — same change rebased onto the CURRENT `~/gki-port/vendor/techpack/audio/asoc/lahaina.c` (where the no_host_mode lines were already deleted); `patch -p1 --dry-run` OK from `~/gki-port/vendor` root as of this run (vendor was a moving target — re-check). Other machine drivers (bengal/holi/kona) have the same lines; only lahaina is needed for haydn.
- Not done: other users of `hw_no_buffer`/no_host in components (grep haydn techpack/audio: none besides the dai-link lines).

## 6. What I could NOT find / unverified
- waipio/kalama audio machine driver + any no_host_mode replacement (audioreach-driver repo not public via CodeLinaro anon; LineageOS/other GitHub mirrors asked for credentials -> repo names guessed wrong / private).
- Whether Qualcomm GKI kernels carry the hostless core patch in their msm-kernel tree (likely; public audio code still uses the field).
- Nothing was compiled or run; all patches untested beyond apply-check. Display patches from Qualcomm are references only (do not apply cleanly); I did not generate a display patch because the other agent has an already-working local scheme in vendor and re-porting the wrapper (~1200 lines, 12 files) is a design decision for the caller.

## 7. URLs / refs
- https://git.codelinaro.org/clo/la/platform/vendor/opensource/display-drivers.git  branches display-kernel.lnx.5.10.r2-rel, .5.10.r11-rel, .5.15.1.r84-rel, .5.4.4.r3-rel (no wrapper there -> wrapper introduced between 5.4.4.r3 and 5.10.r2)
- https://git.codelinaro.org/clo/la/platform/vendor/opensource/audio-kernel.git  branches audio-kernel.lnx.5.15.r81-rel, audio-kernel.lnx.6.0.r67-rel, audio-drivers.lnx.5.0.r84-rel, audio-drivers.lnx.3.1.r24-rel, LA.UM.10.9.1.r1
- Commits: display d00d4813 (msm_mode), 08358fd8 (vrefresh), dee5134f (seamless flag), c3c68347 (custom DSI flags); audio a0ab3762 (aif_name tables).
