/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * SMK-37 Pro port: Copyright (C) 2026 M. Geisler (genkigenki/makkuro)
 * Ported to the M-Vave SMK-37 by andrii.tsyhanok (ra5ta). */
/* FM-106 on the M-Vave SMK-37 (BOARD_SMK37; SMK37.md).
 *
 *   keys        all 37, C3..C6 at OCTAVE 0 (keybed 5..31 are the FM-1's F3..G5; C3..E3 and G#5..C6 extend
 *               below and above). Velocity scales the voice VCA and records into the step sequencer.
 *   pads        on the SEQUENCER page: 16-step grid (1..8 top row, 9..16 bottom row) toggling/selecting steps;
 *               on all other pages: the 16 white keys F3..G5 (bottom row F3..F4, top row G4..G5) with velocity.
 *               Lit in the Juno-106 screen palette (cyan, Roland amber, Roland red, white).
 *   faders      4 banks cycled by FADER BANK (lit on B/C/D):
 *                 A (VCF): FREQ, RES, ENV, LFO
 *                 B (ENV): ATK, DEC, SUS, REL
 *                 C (DCO): SUB, NOISE, PWM, DCOLFO
 *                 D (FX):  CHORUS, HPF, TAPE MIX, VCA LEVEL
 *               A fader acts only once it moves (including after boot or a bank switch), so patches never jump.
 *   wheels      pitch = +-2 semitones (g_synth.pitch_bend_val, scaled by B.DCO / B.VCF); mod = DCO LFO depth.
 *   < >         step through the edit pages (VCF .. SEQ).
 *   KNOB BANK   held: panel check diagnostic screen (flash JEDEC, trimdata, ADC, faders, wheels, keys, pads).
 */
#pragma once
#include "smk_wheel.h"

static const uint8_t SMK_COL_CYAN[3]  = {0, 55, 85};
static const uint8_t SMK_COL_AMBER[3] = {85, 55, 5};
static const uint8_t SMK_COL_RED[3]   = {120, 15, 10};
static const uint8_t SMK_COL_WHITE[3] = {140, 140, 140};
static const uint8_t SMK_COL_BEAT[3]  = {0, 22, 35};
static const uint8_t SMK_COL_DIM[3]   = {8, 10, 14};

static uint32_t smk_bank;                       /* 0=VCF, 1=ENV, 2=DCO, 3=FX */
static uint8_t smk_fad_last[4] = {0xFF, 0xFF, 0xFF, 0xFF};
static uint8_t smk_ext_note[FM1_NKEY];          /* note an outer key started (+1; 0 = none) */
static uint8_t smk_pad_playing[SMK_NPAD];       /* note a pad started (+1; 0 = none) */
static uint32_t smk_pad_t[SMK_NPAD];            /* debounce timestamp for SEQ step pad toggles */
static int32_t smk_last_bend, smk_last_mod;

static const char *smk_fader_bank_short(void)
{
    static const char *const B[4] = {"FB:VCF", "FB:ENV", "FB:DCO", "FB:FX"};
    return B[smk_bank & 3u];
}

static void fm106_smk_init(void)
{
    smk_pad_events = 1;                         /* fm106_smk.h handles pad events directly */
}

static void smk_release_pad_notes(void)
{
    uint32_t p;
    uint8_t och = (g_synth.midi_out_ch - 1u) & 0x0Fu;
    for (p = 0; p < SMK_NPAD; p++) {
        if (smk_pad_playing[p]) {
            uint8_t n = (uint8_t)(smk_pad_playing[p] - 1u);
            smk_pad_playing[p] = 0;
            if (g_synth.midi_local) fm106_key_off(&g_synth, n);
            midi_send(0x80u | och, n, 0);
            seq_note_release(n);
        }
    }
}

/* ---- Outer 10 keys (C3..E3, G#5..C6) ---- */
static void smk_outer(uint32_t base)
{
    int32_t e;
    uint8_t och = (g_synth.midi_out_ch - 1u) & 0x0Fu;
    while ((e = smk_extkey_take()) >= 0) {
        uint32_t kk = ((uint32_t)e >> 8) % FM1_NKEY, vel = (uint32_t)e & 0x7Fu;
        if (vel) {
            int32_t nt = (int32_t)base + (int32_t)kk - (int32_t)SMK_KEY_F3;
            if (smk_ext_note[kk] || nt < 0 || nt > 127) continue;
            uint8_t n = (uint8_t)nt;
            smk_ext_note[kk] = (uint8_t)(n + 1u);
            if (g_synth.midi_local) fm106_key_on(&g_synth, n, vel);
            midi_send(0x90u | och, n, vel);
            if (g_ui_mode == UI_MODE_NORMAL && g_current_page == PAGE_SEQ) {
                seq_note_entry(n, (uint8_t)vel);
                g_dirty_screen = 1;
            }
        } else if (smk_ext_note[kk]) {
            uint8_t n = (uint8_t)(smk_ext_note[kk] - 1u);
            smk_ext_note[kk] = 0;
            if (g_synth.midi_local) fm106_key_off(&g_synth, n);
            midi_send(0x80u | och, n, 0);
            seq_note_release(n);
        }
    }
}

/* ---- 16 velocity-sensitive pads: 16-step grid on PAGE_SEQ, 16 white keys F3..G5 elsewhere ---- */
static void smk_pads(uint32_t base)
{
    static uint8_t was_seq = 0;
    uint8_t is_seq = (g_ui_mode == UI_MODE_NORMAL && g_current_page == PAGE_SEQ);
    if (is_seq && !was_seq) {
        smk_release_pad_notes();
    }
    was_seq = is_seq;

    int32_t e;
    uint8_t och = (g_synth.midi_out_ch - 1u) & 0x0Fu;
    while ((e = smk_pad_take()) >= 0) {
        uint32_t p = ((uint32_t)e >> 8) & 15u, vel = (uint32_t)e & 0x7Fu;
        if (is_seq) {
            if (!vel || fm1_ms - smk_pad_t[p] < 120u) continue;
            smk_pad_t[p] = fm1_ms;
            fm106_seq_t *s = &g_synth.seq;
            uint16_t len = s->slen ? s->slen : 1u;
            uint16_t idx = (uint16_t)((g_seq_view_step + p) % len);
            g_seq_cursor = idx;
            fm1_irq_off();
            fm106_step_t *st = &s->step[idx];
            if (st->n > 0) {
                st->n = 0;
                st->time = FM106_ST_NOTE;
                st->flags = 0;
                st->acc = 0;
                st->vel = 0;
                st->probability = 0;
                st->ratchet = 0;
                fm106_plock_clear_step(s, idx);
            } else {
                st->note[0] = g_seq_row;
                st->n = 1;
                st->time = FM106_ST_NOTE;
                st->vel = (uint8_t)vel;
                g_seq_last_pitch = g_seq_row;
            }
            fm1_irq_on();
            g_seq_dirty = 1;
            g_dirty_screen = 1;
        } else {
            if (vel) {
                if (smk_pad_playing[p]) continue;
                uint32_t w = SMK_WHITE_OF_PAD(p);
                uint32_t n = base + SMK_WHITE_NOTE[w];
                if (n > 127u) continue;
                smk_pad_playing[p] = (uint8_t)(n + 1u);
                if (g_synth.midi_local) fm106_key_on(&g_synth, n, vel);
                midi_send(0x90u | och, n, vel);
            } else if (smk_pad_playing[p]) {
                uint8_t n = (uint8_t)(smk_pad_playing[p] - 1u);
                smk_pad_playing[p] = 0;
                if (g_synth.midi_local) fm106_key_off(&g_synth, n);
                midi_send(0x80u | och, n, 0);
            }
        }
    }
}

/* ---- Extra SMK-37 buttons: FADER BANK, <, > ---- */
static void smk_buttons(uint32_t b)
{
    if (b & (1u << BTN_FADER_BANK)) {
        static const char *const BNAME[4] = {
            "FADERS A: VCF", "FADERS B: ENV", "FADERS C: DCO", "FADERS D: FX"
        };
        smk_bank = (smk_bank + 1u) & 3u;
        for (uint32_t i = 0; i < 4u; i++) smk_fad_last[i] = 0xFF;
        fm106_set_banner(BNAME[smk_bank], "");
        g_dirty_screen = 1;
    }
    if (b & ((1u << BTN_LEFT) | (1u << BTN_RIGHT))) {
        if (g_ui_mode == UI_MODE_NORMAL) {
            g_seq_menu_on = 0;
            g_note_menu_on = 0;
            if (b & (1u << BTN_RIGHT))
                g_current_page = (g_current_page + 1u) % PAGE_COUNT;
            else
                g_current_page = (g_current_page + PAGE_COUNT - 1u) % PAGE_COUNT;
            g_dirty_screen = 1;
        }
    }
}

static void smk_banner_val(const char *lbl, uint32_t v)
{
    char num[8];
    if (v >= 100u) {
        num[0] = (char)('0' + v / 100u);
        num[1] = (char)('0' + (v / 10u) % 10u);
        num[2] = (char)('0' + v % 10u);
        num[3] = '\0';
    } else if (v >= 10u) {
        num[0] = (char)('0' + v / 10u);
        num[1] = (char)('0' + v % 10u);
        num[2] = '\0';
    } else {
        num[0] = (char)('0' + v);
        num[1] = '\0';
    }
    fm106_set_banner(lbl, num);
}

/* ---- 4 faders across 4 banks with pickup guard ---- */
static void smk_faders(void)
{
    for (uint32_t i = 0; i < 4u; i++) {
        uint8_t v = fm1_in.fader[i];
        if (smk_fad_last[i] == 0xFF || fm1_in.frames < 200u) {
            smk_fad_last[i] = v;
            continue;
        }
        if (v == smk_fad_last[i]) continue;
        smk_fad_last[i] = v;

        switch (smk_bank & 3u) {
        case 0: /* Bank A: VCF */
            if (i == 0)      { g_synth.vcf_cutoff = v;    smk_banner_val("CUTOFF ", v); }
            else if (i == 1) { g_synth.vcf_resonance = v; smk_banner_val("RESO ", v); }
            else if (i == 2) { g_synth.vcf_env_mod = v;   smk_banner_val("VCF ENV ", v); }
            else             { g_synth.vcf_lfo_mod = v;   smk_banner_val("VCF LFO ", v); }
            break;
        case 1: /* Bank B: ENV */
            if (i == 0)      { g_synth.env_a = v; smk_banner_val("ATTACK ", v); }
            else if (i == 1) { g_synth.env_d = v; smk_banner_val("DECAY ", v); }
            else if (i == 2) { g_synth.env_s = v; smk_banner_val("SUSTAIN ", v); }
            else             { g_synth.env_r = v; smk_banner_val("RELEASE ", v); }
            for (uint32_t vi = 0; vi < FM106_NUM_VOICES; vi++)
                fm106_adsr_params(&g_synth.voice[vi].adsr, g_synth.env_a, g_synth.env_d, g_synth.env_s, g_synth.env_r);
            break;
        case 2: /* Bank C: DCO */
            if (i == 0) {
                g_synth.dco_sub_level = v;
                g_synth.dco_sub_on = v > 0 ? 1u : 0u;
                for (uint32_t vi = 0; vi < FM106_NUM_VOICES; vi++) {
                    g_synth.voice[vi].dco.sub_level = v;
                    g_synth.voice[vi].dco.sub_on = g_synth.dco_sub_on;
                }
                smk_banner_val("SUB LVL ", v);
            } else if (i == 1) {
                g_synth.dco_noise_level = v;
                for (uint32_t vi = 0; vi < FM106_NUM_VOICES; vi++)
                    g_synth.voice[vi].dco.noise_level = v;
                smk_banner_val("NOISE ", v);
            } else if (i == 2) {
                g_synth.dco_pwm_depth = v;
                smk_banner_val("PWM ", v);
            } else {
                g_synth.dco_lfo_depth = v;
                smk_banner_val("DCO LFO ", v);
            }
            break;
        default: /* Bank D: FX */
            if (i == 0) {
                uint8_t cm = (uint8_t)(v >> 5);
                g_synth.chorus.mode = cm;
                fm106_set_banner("CHORUS ", N_CHOR[cm & 3u]);
            } else if (i == 1) {
                uint8_t hm = (uint8_t)(v >> 5);
                g_synth.hpf.mode = hm;
                fm106_set_banner("HPF ", N_HPF[hm & 3u]);
            } else if (i == 2) {
                g_synth.fx[0].mix = v;
                g_synth.fx[0].type = v > 0 ? 1u : 0u;
                smk_banner_val("TAPE MIX ", v);
            } else {
                g_synth.vca_level = v;
                smk_banner_val("VCA LVL ", v);
            }
            break;
        }
        g_dirty_screen = 1;
    }
}

/* ---- Pitch and Modulation Wheels ---- */
static void smk_wheels(void)
{
    enum { DEAD = 12, MOD_LO = 485, MOD_HI = 615 };
    static smk_pw_t pw;
    static int32_t mlo, mhi, last_b = 0x7FFFFFFF, last_m = -1;
    int32_t m = fm1_in.wheel[1], mw, b;
    if (fm1_in.frames < 300u)
        return;
    if (!mhi) {
        mlo = m < MOD_LO ? m : MOD_LO;
        mhi = m > MOD_HI ? m : MOD_HI;
    }
    if (m < mlo) mlo = m;
    if (m > mhi) mhi = m;
    mw = mhi - m <= DEAD ? 0 : (mhi - m - DEAD) * 127 / (mhi - mlo - DEAD > 1 ? mhi - mlo - DEAD : 1);
    mw = mw < 0 ? 0 : mw > 127 ? 127 : mw;
    b = smk_pw_bend(&pw, fm1_in.wheel[0], fm1_ms);
    if (b != last_b) {
        last_b = b;
        smk_last_bend = b;
        g_synth.pitch_bend_val = (int16_t)b;
    }
    if (mw != last_m) {
        last_m = mw;
        smk_last_mod = mw;
        g_synth.dco_lfo_depth = (uint8_t)mw;
        g_dirty_screen = 1;
    }
}

/* ---- Pad RGB LEDs & Extra Button LEDs ---- */
static void smk_pad_col(uint32_t p, const uint8_t *c)
{
    padled_set(p, c[0], c[1], c[2]);
}

static void smk_leds(uint32_t base, uint32_t voice_active)
{
    uint32_t p;
    if (g_ui_mode == UI_MODE_NORMAL && g_current_page == PAGE_SEQ) {
        fm106_seq_t *s = &g_synth.seq;
        uint16_t len = s->slen ? s->slen : 1u;
        int32_t ph = s->playing ? (int32_t)seq_ph_idx(s) : -1;
        for (p = 0; p < SMK_NPAD; p++) {
            uint16_t idx = (uint16_t)((g_seq_view_step + p) % len);
            if (ph >= 0 && idx == (uint16_t)ph)
                smk_pad_col(p, SMK_COL_WHITE);
            else if (idx == g_seq_cursor)
                smk_pad_col(p, SMK_COL_RED);
            else if (s->step[idx].n > 0)
                smk_pad_col(p, SMK_COL_AMBER);
            else if ((idx & 3u) == 0u)
                smk_pad_col(p, SMK_COL_BEAT);
            else
                smk_pad_col(p, SMK_COL_DIM);
        }
    } else {
        for (p = 0; p < SMK_NPAD; p++) {
            uint32_t w = SMK_WHITE_OF_PAD(p);
            uint32_t k = SMK_WHITE_NOTE[w];
            uint32_t nt = base + k;
            int sounding = (smk_pad_playing[p] != 0);
            for (uint32_t v = 0; v < FM106_NUM_VOICES && !sounding; v++) {
                if ((voice_active & (1u << v)) && g_synth.voice[v].note == nt)
                    sounding = 1;
            }
            if (sounding)
                smk_pad_col(p, SMK_COL_RED);
            else if ((nt % 12u) == 0u || k == 0u)
                smk_pad_col(p, SMK_COL_AMBER);
            else
                smk_pad_col(p, SMK_COL_CYAN);
        }
    }
    fm1_led_key(BTN_FADER_BANK, smk_bank != 0u);
    fm1_led_key(BTN_KNOB_BANK, (fm1_in.buttons >> BTN_KNOB_BANK) & 1u);
    fm1_led_key(BTN_LEFT, 1);
    fm1_led_key(BTN_RIGHT, 1);
    padled_flush();
}

static void smk_poll(uint32_t base)
{
    smk_outer(base);
    smk_pads(base);
    smk_faders();
    smk_wheels();
}

/* ---- KNOB BANK held: Panel Check diagnostic screen ---- */
static char *smk_put_str(char *d, const char *s)
{
    while (*s) *d++ = *s++;
    *d = '\0';
    return d;
}

static char *smk_put_int(char *d, int32_t v)
{
    char tmp[12];
    int i = 0;
    if (v < 0) { *d++ = '-'; v = -v; }
    if (v == 0) { *d++ = '0'; *d = '\0'; return d; }
    while (v > 0 && i < 11) { tmp[i++] = (char)('0' + (v % 10)); v /= 10; }
    while (i > 0) *d++ = tmp[--i];
    *d = '\0';
    return d;
}

static void smk_put_hex(char *s, uint32_t v, uint32_t n)
{
    for (uint32_t k = 0; k < n; k++)
        s[k] = "0123456789ABCDEF"[(v >> (4u * (n - 1u - k))) & 15u];
    s[n] = '\0';
}

static int smk_check(void)
{
    static uint32_t on, t;
    static char ln[12][32];
    uint32_t i, k;
    char *p;
    if (!((fm1_in.buttons >> BTN_KNOB_BANK) & 1u)) {
        if (on) { on = 0; g_dirty_screen = 1; }
        return 0;
    }
    if (on && fm1_ms - t < 100u) return 1;
    on = 1;
    t = fm1_ms;
    for (i = 0; i < 12u; i++) ln[i][0] = '\0';
    smk_put_str(ln[0], "PANEL CHECK");
    p = smk_put_str(ln[1], "FLASH ");
    smk_put_hex(p, smk_jedec, 6);
    smk_put_str(ln[1] + 12, smk_trim_ok ? " TRIM OK" : " TRIM DEF");
    p = smk_put_int(smk_put_str(ln[2], "ADC "), (int32_t)(fm1_in.adc_ok % 100000u));
    smk_put_int(smk_put_str(p, " MISS "), (int32_t)(fm1_in.adc_miss % 10000u));
    p = smk_put_str(ln[3], "FADER");
    for (k = 0; k < 4u; k++) p = smk_put_int(smk_put_str(p, " "), fm1_in.fader[k]);
    smk_put_int(smk_put_str(p, " BAT "), fm1_in.batt);
    p = smk_put_int(smk_put_str(ln[4], "WHEEL "), fm1_in.wheel[0]);
    p = smk_put_int(smk_put_str(p, " "), fm1_in.wheel[1]);
    p = smk_put_int(smk_put_str(p, " B"), smk_last_bend);
    smk_put_int(smk_put_str(p, " M"), smk_last_mod);
    p = smk_put_str(ln[5], "BTN ");
    smk_put_hex(p, fm1_in.buttons, 5);
    p += 5;
    for (k = 0; k < FM1_NKEY && !((fm1_in.keys >> k) & 1u); k++) ;
    if (k < FM1_NKEY) {
        p = smk_put_int(smk_put_str(p, " KEY "), (int32_t)k);
        smk_put_int(smk_put_str(p, " V"), fm1_in.key_vel[k]);
    }
    if (smk_store_cleared) smk_put_str(ln[6], "STORE: OTHER DATA CLEARED");
    smk_put_str(ln[7], "PADS: READING - BASELINE");
    for (i = 0; i < 4u; i++) {
        p = smk_put_str(smk_put_int(smk_put_str(smk_put_int(ln[8 + i], (int32_t)(4u * i + 1u)), "-"),
                                    (int32_t)(4u * i + 4u)), ":");
        for (k = 4u * i; k < 4u * i + 4u; k++)
            p = smk_put_int(smk_put_str(p, " "), (int32_t)fm1_in.pad_raw[k] - (int32_t)fm1_in.pad_base[k]);
    }
    for (k = 0; k < 3u; k++) {
        cv_begin(240, 80, C_BG);
        for (i = 0; i < 4u; i++) {
            uint32_t row = 4u * k + i;
            cv_text(6, (int32_t)i * 19 + 2, &FONT_S, ln[row], row == 0u ? C_ROLAND_AMBER : C_TEXT_WHITE);
        }
        cv_blit(0, 80u * k);
    }
    return 1;
}

#ifdef DINGHY_HOST
static void host_dump(void)
{
    uint32_t p;
    printf("%6u ms  PADS", fm1_ms);
    for (p = 0; p < 16u; p++) printf(" %06X", padled_rgb[p]);
    printf("\n%6u ms  STATE bank=%u page=%u patch=%u oct=%d cutoff=%u res=%u env=%u lfo=%u atk=%u dec=%u sus=%u rel=%u"
           " sub=%u noise=%u pwm=%u dcolfo=%u cho=%u hpf=%u tapemix=%u vca=%u bend=%d mod=%d master=%d seq_n0=%u seq_n3=%u seq_cur=%u\n",
           fm1_ms, smk_bank, g_current_page, g_synth.patch_idx, (int)g_synth.octave_shift,
           g_synth.vcf_cutoff, g_synth.vcf_resonance, g_synth.vcf_env_mod, g_synth.vcf_lfo_mod,
           g_synth.env_a, g_synth.env_d, g_synth.env_s, g_synth.env_r,
           g_synth.dco_sub_level, g_synth.dco_noise_level, g_synth.dco_pwm_depth, g_synth.dco_lfo_depth,
           g_synth.chorus.mode, g_synth.hpf.mode, g_synth.fx[0].mix, g_synth.vca_level,
           (int)g_synth.pitch_bend_val, (int)smk_last_mod, (int)smk_master,
           (unsigned)g_synth.seq.step[0].n, (unsigned)g_synth.seq.step[3].n, (unsigned)g_seq_cursor);
}
#endif
