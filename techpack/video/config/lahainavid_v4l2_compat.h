/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Linux 5.10 v4l2-controls.h has V4L2_MPEG_VIDEO_BITRATE_MODE_CQ = 2, while the
 * lahaina msm_vidc UAPI (media/msm_vidc_utils.h) keeps the msm-5.4 values
 * (CBR_VFR = 2 ... CQ = 5) that the vendor codec2/OMX blobs use. Rename the
 * upstream enumerator so msm_vidc_utils.h can define the msm-5.4 one.
 */
#define V4L2_MPEG_VIDEO_BITRATE_MODE_CQ V4L2_MPEG_VIDEO_BITRATE_MODE_CQ_UPSTREAM
#include <linux/v4l2-controls.h>
#undef V4L2_MPEG_VIDEO_BITRATE_MODE_CQ
