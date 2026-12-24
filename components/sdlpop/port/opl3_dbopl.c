// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// The three calls that SDLPoP's MIDI player (midi.c) makes to its synthesizer
// (opl3.h), on the DOSBox one (components/dbopl). SDLPoP's own, Nuked OPL3, is
// exact but takes most of a core here. The game's music uses 9 voices and the
// first four waveforms, so the chip stays in its OPL2 mode, which also has
// Nuked's loudness.

#include <string.h>

#include "dbopl_c.h"
#include "opl3.h"
#include "pop_port.h"

#define REG_WAVEFORM_SELECT 0x01
#define REG_OPL3_MODE       0x105

static dbopl_t* synth;
static Bit32u   synth_rate;

void OPL3_Reset(opl3_chip* chip, Bit32u samplerate)
{
    (void)chip;
    if (synth == NULL || synth_rate != samplerate) {
        dbopl_free(synth);
        synth      = dbopl_new(samplerate);
        synth_rate = samplerate;
    } else {
        dbopl_reset(synth);
    }
    if (synth != NULL) {
        dbopl_write(synth, REG_WAVEFORM_SELECT, 0x20);
    }
}

void OPL3_WriteReg(opl3_chip* chip, Bit16u reg, Bit8u v)
{
    (void)chip;
    if (synth != NULL && reg != REG_OPL3_MODE) {
        dbopl_write(synth, reg, v);
    }
}

void OPL3_GenerateStream(opl3_chip* chip, Bit16s* sndptr, Bit32u numsamples)
{
    (void)chip;
    if (synth != NULL) {
        dbopl_generate(synth, sndptr, numsamples);
    } else {
        memset(sndptr, 0, numsamples * 2 * sizeof(Bit16s));
    }
}

void pop_music_prepare(unsigned rate)
{
    OPL3_Reset(NULL, rate);
}
