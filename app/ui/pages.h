/* Copyright (c) 2026 Conte Audio Lab */
/* The pages beside the main screen (ui/pages.c): ARP, SEQ, CHORD, GLOBAL and the patch's sections (ui/patch.c), their
 * settings turned and drawn in the main screen's language (ui/panel.h). Portable: app.c gives them the encoders and takes the settings changed. */
#pragma once
#include <stdint.h>

#include "reverb.h"
#include "patch.h"
#include "perform.h"

enum { PAGE_MAIN, PAGE_ARP, PAGE_SEQ, PAGE_CHORD, PAGE_GLOBAL, PAGE_PATCH, PAGE_KEYS, PAGE_REVERB, NPAGE };
#define NFXCH (NGLOBAL - GLOBAL_CHORUS)  /* the chorus's rows: on the FX page, above the reverb's */
/* the PATCH page (GLO again): a patch's own, over the GLOBAL page's */
enum { KEYF_STEREO, KEYF_LOW, KEYF_HIGH, KEYF_OUT, KEYF_CTL, KEYF_CHORUS, KEYF_REV, KEYF_RVMIX, KEYF_RVDECAY, NKEYF };
enum { ARPF_MODE, ARPF_RANGE, ARPF_TEMPO, ARPF_DIV, ARPF_GATE, ARPF_LATCH, NARPF };
enum { SEQF_STEPS, SEQF_PULSES, SEQF_ROTATE, SEQF_NOTE };      /* a track's, on K1 .. K4 */
enum { SEQC_TEMPO, SEQC_DIV, SEQC_GATE };                      /* the clock row's, on K1 .. K3 */
#define SEQ_ROWS (SEQ_TRACKS + 1)
enum { CHORDF_KEY, CHORDF_SCALE, CHORDF_TYPE, CHORDF_VOICING, NCHORDF };
enum { GLOBAL_OCTAVE, GLOBAL_LINK, GLOBAL_PRESETS, GLOBAL_BLE, GLOBAL_IN, GLOBAL_CHANNEL, GLOBAL_LOW, GLOBAL_HIGH,
       GLOBAL_KEYCTL, GLOBAL_STEREO,
       GLOBAL_CHORUS, GLOBAL_CHNOISE, GLOBAL_CHMIX, GLOBAL_CHOUT, NGLOBAL };

/* Ableton Link as app.c finds it: off; on with no Wi-Fi network kept; looking for those kept; joining one; the last
 * join failed (link_why); joined and alone in its session; following a session with peers */
enum { LINK_OFF, LINK_NO_NET, LINK_SEARCHING, LINK_CONNECTING, LINK_FAILED, LINK_ALONE, LINK_FOLLOW };

typedef struct {
    int page;
    uint8_t sel[NPAGE];                  /* each page's row */
    pf_cfg_t cfg;
    int8_t octave;                       /* -4 .. +2 */
    uint8_t midi_ch;                     /* the keys' MIDI out channel, 0 .. 15 */
    uint8_t midi_in;                     /* the channel listened to, 1 .. 16; 0 all */
    uint8_t key_lo, key_hi;              /* the notes the keys send out */
    uint8_t keyctl;                      /* the black keys as performance controls */
    uint8_t spread;                      /* stereo, 0 .. 100 */
    uint8_t chorus;                      /* 0 off, 1 I, 2 II */
    uint8_t ch_noise, ch_mix, ch_out;    /* hiss; 0 .. 100; 0 stereo, 1 mono, 2 wide */
    uint8_t rv[NRV];                     /* the reverb's controls (reverb.h) */
    uint8_t pk[NKEYF];                   /* the patch's: 0 GLOBAL, else the value + 1 (stereo: tens + 1) */
    uint8_t pk_ok;                       /* the patch can keep them (000 .. 199) */
    uint8_t link;                        /* Ableton Link on */
    uint8_t ignore;                      /* the presets' extras are not used (ui/extras.h) */
    uint8_t ble;                         /* Bluetooth on */
    int arp_on, seq_on, chord_on;
    int link_state, link_peers, link_bpm10;
    char link_why[24];
    int ext;                             /* MIDI clock is coming */
    int seq_key, seq_octave;             /* the sequencer's transposition, and its step (the seq_t's count) */
    uint32_t seq_count;
    patch_t patch;
} pages_t;

void pages_select(pages_t *g, int delta);                    /* SEL / PARAMETER: the row */
int pages_turn(pages_t *g, int knob, int delta);             /* K1 .. K4 (0 .. 3), or -1 ALGO, the row's value:
                                                              * 1 a setting changed */
const char *pages_key_name(int note);                        /* "C" .. "B" */
void pages_value(const pages_t *g, char *name, char *value); /* the selected row in words (24 bytes each) */
void pages_draw(uint16_t *px, int y0, int h, const pages_t *g);
