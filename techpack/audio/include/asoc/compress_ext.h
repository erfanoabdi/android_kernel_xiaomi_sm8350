/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * QTI extensions of the ALSA compress/hwdep UAPI that the msm-5.4 QGKI kernel
 * carried in include/uapi/sound/{compress_params,compress_offload,asound}.h.
 * The 5.10 GKI uapi headers do not have them; the values here are identical
 * to the 5.4 ones so the audio HAL keeps talking to the same numbers.
 */
#ifndef _AUDIO_COMPRESS_EXT_H
#define _AUDIO_COMPRESS_EXT_H

#include <linux/types.h>
#include <sound/asound.h>
#include <sound/compress_params.h>
#include <sound/compress_offload.h>

/* compress_params.h */
#define COMPRESSED_TIMESTAMP_FLAG 0x0001

#define SND_AUDIOCODEC_TRUEHD                ((__u32) 0x00001001)
#define SND_AUDIOCODEC_DTS_PASS_THROUGH      ((__u32) 0x00001002)
#define SND_AUDIOCODEC_DTS_LBR               ((__u32) 0x00001003)
#define SND_AUDIOCODEC_DTS_TRANSCODE_LOOPBACK ((__u32) 0x00001004)
#define SND_AUDIOCODEC_PASS_THROUGH          ((__u32) 0x00001005)
#define SND_AUDIOCODEC_MP2                   ((__u32) 0x00001006)
#define SND_AUDIOCODEC_DTS_LBR_PASS_THROUGH  ((__u32) 0x00001007)
#define SND_AUDIOCODEC_AC3                   ((__u32) 0x00001008)
#define SND_AUDIOCODEC_AC3_PASS_THROUGH      ((__u32) 0x00001009)
#define SND_AUDIOCODEC_DTS                   ((__u32) 0x0000100A)
#define SND_AUDIOCODEC_EAC3                  ((__u32) 0x0000100B)

struct snd_codec_metadata {
	__u32 length;
	__u32 offset;
	__u64 timestamp;
	__u32 reserved[4];
};

/* compress_offload.h */
struct snd_compr_audio_info {
	__u32 frame_size;
	__u32 reserved[15];
} __attribute__((packed, aligned(4)));

#define SND_COMPR_AUDIO_INFO

#define SNDRV_COMPRESS_RENDER_MODE_AUDIO_MASTER 0
#define SNDRV_COMPRESS_RENDER_MODE_STC_MASTER 1
#define SNDRV_COMPRESS_RENDER_MODE_TTP 2

#define SNDRV_COMPRESS_CLK_REC_MODE_NONE 0
#define SNDRV_COMPRESS_CLK_REC_MODE_AUTO 1

enum sndrv_compress_latency_mode {
	SNDRV_COMPRESS_LEGACY_LATENCY_MODE = 0,
	SNDRV_COMPRESS_LOW_LATENCY_MODE = 1,
};

/* metadata keys following SNDRV_COMPRESS_ENCODER_PADDING/DELAY (1, 2) */
enum sndrv_compress_encoder_ext {
	SNDRV_COMPRESS_PATH_DELAY = 3,
	SNDRV_COMPRESS_RENDER_MODE = 4,
	SNDRV_COMPRESS_CLK_REC_MODE = 5,
	SNDRV_COMPRESS_RENDER_WINDOW = 6,
	SNDRV_COMPRESS_START_DELAY = 7,
	SNDRV_COMPRESS_ENABLE_ADJUST_SESSION_CLOCK = 8,
	SNDRV_COMPRESS_ADJUST_SESSION_CLOCK = 9,
	SNDRV_COMPRESS_LATENCY_MODE = 10,
};

#define SNDRV_COMPRESS_PATH_DELAY SNDRV_COMPRESS_PATH_DELAY
#define SNDRV_COMPRESS_RENDER_MODE SNDRV_COMPRESS_RENDER_MODE
#define SNDRV_COMPRESS_CLK_REC_MODE SNDRV_COMPRESS_CLK_REC_MODE
#define SNDRV_COMPRESS_RENDER_WINDOW SNDRV_COMPRESS_RENDER_WINDOW
#define SNDRV_COMPRESS_START_DELAY SNDRV_COMPRESS_START_DELAY
#define SNDRV_COMPRESS_ENABLE_ADJUST_SESSION_CLOCK \
		SNDRV_COMPRESS_ENABLE_ADJUST_SESSION_CLOCK
#define SNDRV_COMPRESS_ADJUST_SESSION_CLOCK SNDRV_COMPRESS_ADJUST_SESSION_CLOCK
#define SNDRV_COMPRESS_LATENCY_MODE SNDRV_COMPRESS_LATENCY_MODE

/* handled by the 5.4 QGKI compress core only; GKI 5.10 core returns -ENOTTY */
#define SNDRV_COMPRESS_SET_NEXT_TRACK_PARAM\
				_IOW('C', 0x80, union snd_codec_options)

#define SNDRV_COMPRESS_DSP_POSITION 10

/* asound.h: appended after SNDRV_HWDEP_IFACE_FW_FIREFACE like on 5.4 */
#define SNDRV_HWDEP_IFACE_AUDIO_BE	(SNDRV_HWDEP_IFACE_FW_FIREFACE + 1)
#define SNDRV_HWDEP_IFACE_AUDIO_CODEC	(SNDRV_HWDEP_IFACE_FW_FIREFACE + 2)

#endif /* _AUDIO_COMPRESS_EXT_H */
