extern unsigned char freesio2_irx[];
extern unsigned int size_freesio2_irx;
extern unsigned char freepad_irx[];
extern unsigned int size_freepad_irx;
#include <sbv_patches.h>
#include <iopcontrol.h>
#include <iopheap.h>
#include <tamtypes.h>
#include <kernel.h>
#include <sifrpc.h>
#include <loadfile.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <libpad.h>
#include <audsrv.h>
#include <gsKit.h>
#include <dmaKit.h>

extern unsigned char audsrv_irx[];
extern unsigned int size_audsrv_irx;

static char padBuf[256] __attribute__((aligned(64)));

const float BASE_FREQS[8] = {261.63f, 293.66f, 329.63f, 349.23f, 392.00f, 440.00f, 493.88f, 523.25f};
const u32 DS2_BTNS[8] = {
    PAD_LEFT, PAD_DOWN, PAD_RIGHT, PAD_UP,
    PAD_SQUARE, PAD_CROSS, PAD_CIRCLE, PAD_TRIANGLE
};

typedef struct {
    const char* name;
    int len;
    int notes[8];
} Song;

const Song SONGS[4] = {
    {"Estrellita", 7, {0, 0, 4, 4, 5, 5, 4, 0}},
    {"Super Mario", 6, {2, 2, 2, 0, 2, 4, 0, 0}},
    {"Himno Alegria", 7, {2, 2, 3, 4, 4, 3, 2, 0}},
    {"Cumpleanos", 6, {0, 0, 1, 0, 3, 2, 0, 0}}
};

int octave_mult = 1;
int wave_type = 0;
int active_key = -1;
int active_timer = 0;

void play_ps2_note(int idx, int duration_ms) {
    int sample_rate = 22050;
    int total_samples = (sample_rate * duration_ms) / 1000;
    short buffer[1024];
    float freq = BASE_FREQS[idx] * (octave_mult == 2 ? 2.0f : 1.0f);
    float phase = 0.0f;
    float step = (2.0f * 3.14159265f * freq) / sample_rate;

    active_key = idx;
    active_timer = 15;

    int played = 0;
    while (played < total_samples) {
        int chunk = (total_samples - played > 512) ? 512 : (total_samples - played);
        for (int i = 0; i < chunk; i++) {
            float env = 1.0f - ((float)(played + i) / total_samples);
            float sample = 0.0f;
            if (wave_type == 0) sample = sinf(phase);
            else if (wave_type == 1) sample = (phase < 3.14159f) ? 0.8f : -0.8f;
            else sample = (phase / 3.14159f) - 1.0f;

            short val = (short)(sample * 15000.0f * env);
            buffer[i * 2]     = val;
            buffer[i * 2 + 1] = val;
            phase += step;
            if (phase >= 6.2831853f) phase -= 6.2831853f;
        }
        audsrv_play_audio((char*)buffer, chunk * 4);
        played += chunk;
    }
}

void draw_piano_ui(GSGLOBAL *gsGlobal, int app_mode, int score, int lives, int target_note, int song_idx) {
    u64 Black  = GS_SETREG_RGBAQ(0x12, 0x12, 0x1E, 0x80, 0x00);
    u64 Panel  = GS_SETREG_RGBAQ(0x22, 0x24, 0x38, 0x80, 0x00);
    u64 White  = GS_SETREG_RGBAQ(0xF5, 0xF5, 0xF5, 0x80, 0x00);
    u64 Cyan   = GS_SETREG_RGBAQ(0x00, 0xD2, 0xFF, 0x80, 0x00);
    u64 Pink   = GS_SETREG_RGBAQ(0xFF, 0x2A, 0x85, 0x80, 0x00);
    u64 BlackK = GS_SETREG_RGBAQ(0x10, 0x10, 0x10, 0x80, 0x00);

    gsKit_clear(gsGlobal, Black);
    gsKit_prim_sprite(gsGlobal, 20, 20, 620, 95, 1, Panel);

    if (app_mode > 0) {
        for (int l = 0; l < lives; l++) {
            gsKit_prim_sprite(gsGlobal, 35 + (l * 30), 40, 55 + (l * 30), 60, 2, Pink);
        }
    } else {
        gsKit_prim_sprite(gsGlobal, 35, 40, 120 + (wave_type * 40), 60, 2, Cyan);
    }

    int start_x = 40, key_w = 68, key_gap = 4, top_y = 140, bot_y = 400;

    for (int i = 0; i < 8; i++) {
        int x1 = start_x + i * (key_w + key_gap);
        int x2 = x1 + key_w;
        u64 color = (active_key == i && active_timer > 0) ? Cyan : White;
        gsKit_prim_sprite(gsGlobal, x1, top_y, x2, bot_y, 2, color);
    }

    int black_positions[5] = {0, 1, 3, 4, 5};
    for (int b = 0; b < 5; b++) {
        int idx = black_positions[b];
        int bx1 = start_x + idx * (key_w + key_gap) + (key_w - 18);
        int bx2 = bx1 + 36;
        gsKit_prim_sprite(gsGlobal, bx1, top_y, bx2, top_y + 150, 3, BlackK);
    }

    if (active_timer > 0) active_timer--;
}

int main(int argc, char *argv[]) {
    SifInitRpc(0);
	while (!SifIopReset("", 0)) {};
	while (!SifIopSync()) {};
	SifInitRpc(0);
	sbv_patch_enable_lmb();
	sbv_patch_disable_prefix_check();
    SifExecModuleBuffer(freesio2_irx, size_freesio2_irx, 0, NULL, NULL);
    SifExecModuleBuffer(freepad_irx, size_freepad_irx, 0, NULL, NULL);
    SifLoadModule("rom0:LIBSD", 0, NULL);
    SifExecModuleBuffer(audsrv_irx, size_audsrv_irx, 0, NULL, NULL);

    padInit(0);
    padPortOpen(0, 0, padBuf);

    audsrv_init();
    struct audsrv_fmt_t format = {22050, 16, 2};
    audsrv_set_format(&format);
    audsrv_set_volume(MAX_VOLUME);

    GSGLOBAL *gsGlobal = gsKit_init_global();
	gsGlobal->PSM = GS_PSM_CT24;
	gsGlobal->PSMZ = GS_PSMZ_16S;
	gsGlobal->ZBuffEnable = GS_SETTING_OFF;
	gsGlobal->DoubleBuffering = GS_SETTING_ON;
    gsGlobal->PrimAlphaEnable = GS_SETTING_ON;
    dmaKit_init(D_CTRL_RELE_OFF, D_CTRL_MFD_OFF, D_CTRL_STS_UNSPEC, D_CTRL_STD_OFF, D_CTRL_RCYC_8, 1 << DMA_CHANNEL_GIF);
    dmaKit_chan_init(DMA_CHANNEL_GIF);
    gsKit_init_screen(gsGlobal);
    gsKit_mode_switch(gsGlobal, GS_ONESHOT);

    struct padButtonStatus buttons;
    u32 old_pad = 0, new_pad = 0;

    int app_mode = 0, score = 0, lives = 3;
    int target_note = rand() % 8;
    int song_idx = 0;

    while (1) {
        if (padGetState(0, 0) == PAD_STATE_STABLE) {
            padRead(0, 0, &buttons);
            u32 paddata = 0xffff ^ buttons.btns;
            new_pad = paddata & ~old_pad;
            old_pad = paddata;

            if (new_pad & PAD_SELECT) {
                app_mode = (app_mode + 1) % 3;
                score = 0; lives = 3;
                if (app_mode == 1) {
                    target_note = rand() % 8;
                    play_ps2_note(target_note, 500);
                } else if (app_mode == 2) {
                    song_idx = rand() % 4;
                    for (int n = 0; n < SONGS[song_idx].len; n++) {
                        play_ps2_note(SONGS[song_idx].notes[n], 300);
                    }
                }
            }

            if (new_pad & PAD_L1) {
                wave_type = (wave_type + 1) % 3;
                play_ps2_note(0, 200);
            }

            if (new_pad & PAD_L2) {
                octave_mult = (octave_mult == 1) ? 2 : 1;
                play_ps2_note(7, 200);
            }

            if ((new_pad & PAD_R1) && app_mode > 0) {
                if (app_mode == 1) play_ps2_note(target_note, 500);
                if (app_mode == 2) {
                    for (int n = 0; n < SONGS[song_idx].len; n++) {
                        play_ps2_note(SONGS[song_idx].notes[n], 300);
                    }
                }
            }

            for (int i = 0; i < 8; i++) {
                if (new_pad & DS2_BTNS[i]) {
                    play_ps2_note(i, 320);

                    if (app_mode == 1) {
                        if (i == target_note) {
                            score += 10;
                            target_note = rand() % 8;
                            play_ps2_note(target_note, 500);
                        } else {
                            lives--;
                            if (lives <= 0) { lives = 3; score = 0; }
                        }
                    } else if (app_mode == 2) {
                        if (i >= 4) {
                            int guess = i - 4;
                            if (guess == song_idx) score += 20;
                            else lives--;
                            if (lives <= 0) { lives = 3; score = 0; }
                            song_idx = rand() % 4;
                            for (int n = 0; n < SONGS[song_idx].len; n++) {
                                play_ps2_note(SONGS[song_idx].notes[n], 300);
                            }
                        }
                    }
                }
            }
        }

        gsKit_clear(gsGlobal, GS_SETREG_RGBAQ(0x10, 0x10, 0x20, 0x80, 0x00));
		draw_piano_ui(gsGlobal, app_mode, score, lives, target_note, song_idx);
        gsKit_queue_exec(gsGlobal);
        gsKit_sync_flip(gsGlobal);
    }

    return 0;
}
