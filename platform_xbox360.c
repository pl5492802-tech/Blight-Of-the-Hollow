/* Backend Xbox 360 com o xsdk (xenosworks/xsdk): abre a GPU e o video 720p, le o controle 1 pelo XAM e
 * copia o framebuffer 640x360 do jogo, ampliado 2x, para o buffer de tela (A8R8G8B8 em tiles). */
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "xsdk/audio.h"
#include "xsdk/gpu.h"
#include "xsdk/kernel.h"
#include "xsdk/log.h"
#include "xsdk/present.h"
#include "xsdk/splash.h"
#include "xsdk/texture.h"
#include "xsdk/thread.h"
#include "music.h"
#include "platform.h"

enum { SPLASH_MS = 2000, BUFFERS = 2, SWAP_INTERVAL = 1, BEGIN_TIMEOUT_MS = 5000, MAX_WIDTH = 1280 };

static uint32_t screen_w, screen_h, scale, offx, offy;
static bool failed;
static uint32_t rowbuf[MAX_WIDTH * 2];

/* ---------- musica de fundo: uma thread propria alimenta o audio do console (xsdk_audio_*), quadro a quadro ---------- */
enum { FEED_WAIT_MS = 100, FEEDER_STACK_BYTES = 64 * 1024, FEEDER_HW_THREAD = 3 };
static const int64_t JOIN_TIMEOUT = -50000000;   /* 100 ns, relativo: 5 s */
static HANDLE feeder;

static uint32_t feed(void *context)
{
	(void)context;
	for (;;) {
		float *frame;
		const NTSTATUS status = xsdk_audio_next_frame(FEED_WAIT_MS, &frame);
		if (status == STATUS_IO_TIMEOUT)
			continue;
		if (status != STATUS_SUCCESS)
			return 0;   /* audio fechado */
		music_fill(frame);
		xsdk_audio_queue_frame();
	}
}

static void audio_start(void)
{
	music_init();
	NTSTATUS status = xsdk_audio_open(0);
	if (!NT_SUCCESS(status)) {
		xsdk_log_write("arthur: xsdk_audio_open falhou: 0x%08X", (unsigned)status);
		return;
	}
	status = xsdk_thread_create(&feeder, FEEDER_STACK_BYTES, feed, NULL);
	if (!NT_SUCCESS(status)) {
		xsdk_log_write("arthur: thread da musica falhou: 0x%08X", (unsigned)status);
		(void)xsdk_audio_close();
		feeder = 0;
		return;
	}
	status = xsdk_thread_place(feeder, FEEDER_HW_THREAD);   /* longe da thread que desenha */
	if (!NT_SUCCESS(status))
		xsdk_log_write("arthur: xsdk_thread_place falhou: 0x%08X", (unsigned)status);
}

static void audio_stop(void)
{
	if (!feeder)
		return;
	const NTSTATUS status = xsdk_audio_close();
	if (!NT_SUCCESS(status))
		xsdk_log_write("arthur: xsdk_audio_close falhou: 0x%08X", (unsigned)status);
	(void)NtWaitForSingleObjectEx(feeder, USER_MODE, 0, &JOIN_TIMEOUT);
	(void)NtClose(feeder);
	feeder = 0;
}

int plat_init(void)
{
	xsdk_log_write("arthur: iniciando");
	const NTSTATUS splash = xsdk_splash_show(SPLASH_MS);
	if (!NT_SUCCESS(splash))
		xsdk_log_write("arthur: xsdk_splash_show falhou: 0x%08X", (unsigned)splash);
	NTSTATUS status = xsdk_gpu_open();
	if (!NT_SUCCESS(status)) {
		xsdk_log_write("arthur: xsdk_gpu_open falhou: 0x%08X", (unsigned)status);
		return 1;
	}
	status = xsdk_present_open(XSDK_DISPLAY_720P, BUFFERS, SWAP_INTERVAL, &screen_w, &screen_h);
	if (!NT_SUCCESS(status)) {
		xsdk_log_write("arthur: xsdk_present_open falhou: 0x%08X", (unsigned)status);
		return 1;
	}
	xsdk_log_write("arthur: tela %ux%u", (unsigned)screen_w, (unsigned)screen_h);
	scale = screen_w >= 2 * SCR_W && screen_h >= 2 * SCR_H ? 2 : 1;
	offx = (screen_w - SCR_W * scale) / 2;
	offy = (screen_h - SCR_H * scale) / 2;
	audio_start();   /* a musica toca ate sair; se o audio falhar, o jogo segue sem som */
	return 0;
}

int plat_poll(Pad *pad)
{
	INPUT_STATE in = { 0 };
	if (failed)
		return 0;
	if (XamInputGetState(0, 0, &in) != ERROR_SUCCESS)
		in = (INPUT_STATE){ 0 };
	const uint16_t b = in.gamepad.buttons;
	unsigned out = 0;
	if (b & INPUT_GAMEPAD_A) out |= B_A;
	if (b & INPUT_GAMEPAD_B) out |= B_B;
	if (b & INPUT_GAMEPAD_X) out |= B_X;
	if (b & INPUT_GAMEPAD_Y) out |= B_Y;
	if (b & INPUT_GAMEPAD_START) out |= B_START;
	if (b & INPUT_GAMEPAD_RIGHT_SHOULDER) out |= B_RB;
	if (in.gamepad.left_trigger > 30) out |= B_LT;
	if (b & INPUT_GAMEPAD_DPAD_LEFT) out |= B_LEFT;
	if (b & INPUT_GAMEPAD_DPAD_RIGHT) out |= B_RIGHT;
	if (b & INPUT_GAMEPAD_DPAD_UP) out |= B_UP;
	if (b & INPUT_GAMEPAD_DPAD_DOWN) out |= B_DOWN;
	pad->btn = out;
	int lx = (int)in.gamepad.thumb_lx * 100 / 32767;
	if (lx > -18 && lx < 18) lx = 0; /* zona morta: o analogico le um pouco fora do centro */
	pad->lx = lx;
	return (b & INPUT_GAMEPAD_BACK) ? 0 : 1;
}

void plat_present(const uint32_t *src)
{
	uint32_t address;
	const NTSTATUS status = xsdk_present_begin(&address, BEGIN_TIMEOUT_MS);
	if (!NT_SUCCESS(status)) {
		xsdk_log_write("arthur: xsdk_present_begin falhou: 0x%08X", (unsigned)status);
		failed = true;
		return;
	}
	XsdkTexture frame;
	if (!NT_SUCCESS(xsdk_texture_init(&frame, XSDK_FORMAT_A8R8G8B8, screen_w, screen_h, 1, true))) {
		failed = true;
		return;
	}
	xsdk_texture_attach(&frame, xsdk_present_pixels(address));
	/* o buffer guarda os bytes B, G, R, A: a palavra do CPU e o ARGB com os bytes invertidos */
	for (uint32_t y = 0; y < SCR_H; y++) {
		uint32_t *row = rowbuf;
		for (uint32_t x = 0; x < SCR_W; x++) {
			const uint32_t v = __builtin_bswap32(src[y * SCR_W + x]);
			for (uint32_t k = 0; k < scale; k++)
				*row++ = v;
		}
		for (uint32_t k = 1; k < scale; k++)
			memcpy(rowbuf + k * SCR_W * scale, rowbuf, SCR_W * scale * 4);
		xsdk_texture_upload_rows(&frame, 0, offy + y * scale, scale, rowbuf, SCR_W * scale * 4);
	}
	xsdk_present_end();
}

void plat_shutdown(void)
{
	audio_stop();
	xsdk_present_close();
	const NTSTATUS status = xsdk_gpu_close();
	if (!NT_SUCCESS(status))
		xsdk_log_write("arthur: xsdk_gpu_close falhou: 0x%08X", (unsigned)status);
	xsdk_log_write("arthur: fim");
}
