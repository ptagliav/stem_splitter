#ifndef BASS_SCORE_H
#define BASS_SCORE_H

#include <stdbool.h>

typedef struct {
    int midi;        // -1 = pausa, altrimenti 28 (E1) .. 64 (E4)
    int staff_step;  // 0 = riga centrale D2 (suono reale basso elettrico)
    bool sharp;      // true se diesis (#)
    int tab_string;  // 0=G, 1=D, 2=A, 3=E (-1 se pausa)
    int tab_fret;    // Tasto 0..20 (-1 se pausa)
    char name[8];    // Es. "E1", "F#2", "--"
    int duration;    // Durata in semicrome (1..16): 0 = continuazione nota precedente
    bool is_attack;  // true sull'attacco della nota/pausa
} BassNote;

void bass_score_analyze(void);
int bass_score_get_total_sixteenths(void);
BassNote bass_score_get_note(int sixteenth_idx);

#endif

