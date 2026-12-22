/* ScummVM Wii U MT-32 regression test. GPL-3.0-or-later.
 * Feed the linked Munt library a fixed chord progression. Keep both ROM
 * buffers alive until the synth has finished rendering. */
#include <stdio.h>
#include <stdlib.h>
#include "audio/softsynth/mt32/c_interface/c_interface.h"

static unsigned char *load_rom(mt32emu_context ctx, const char *name, mt32emu_return_code expected) {
	FILE *f = fopen(name, "rb");
	if (!f || fseek(f, 0, SEEK_END))
		exit(2);
	long size = ftell(f);
	if (size <= 0 || size > 1048576 || fseek(f, 0, SEEK_SET))
		exit(2);
	unsigned char *data = malloc(size);
	if (!data || fread(data, 1, size, f) != (size_t)size || fclose(f))
		exit(2);
	if (mt32emu_add_rom_data(ctx, data, size, NULL) != expected)
		exit(3);
	return data;
}

int main(int argc, char **argv) {
	if (argc != 4)
		return 1;
	mt32emu_report_handler_i handler = {0};
	mt32emu_context ctx = mt32emu_create_context(handler, NULL);
	unsigned char *control = load_rom(ctx, argv[1], MT32EMU_RC_ADDED_CONTROL_ROM);
	unsigned char *pcm = load_rom(ctx, argv[2], MT32EMU_RC_ADDED_PCM_ROM);
	if (mt32emu_open_synth(ctx) != MT32EMU_RC_OK)
		return 4;
	mt32emu_set_midi_delay_mode(ctx, MT32EMU_MDM_IMMEDIATE);
	FILE *out = fopen(argv[3], "wb");
	if (!out)
		return 5;
	unsigned active = 0;
	for (int block = 0; block < 256; block++) {
		int beat = block / 32;
		if (block % 32 == 0 || block % 32 == 28) {
			unsigned velocity = block % 32 ? 0 : 94;
			for (int part = 1; part <= 8; part++) {
				int key = 43 + part * 3 + beat % 4;
				if (mt32emu_play_msg(ctx, (0x90 | part) | (key << 8) | (velocity << 16)) != MT32EMU_RC_OK)
					return 6;
			}
		}
		mt32emu_bit16s samples[512];
		mt32emu_render_bit16s(ctx, samples, 256);
		for (int i = 0; i < 512; i++)
			active += samples[i] != 0;
		if (fwrite(samples, sizeof(samples), 1, out) != 1)
			return 7;
	}
	mt32emu_free_context(ctx);
	free(pcm);
	free(control);
	fprintf(stderr, "%u nonzero samples out of 131072\n", active);
	return fclose(out) || active < 32768;
}
