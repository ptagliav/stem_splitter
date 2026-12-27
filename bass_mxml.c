#include "bass_mxml.h"
#include "bass_score.h"
#include "library.h"
#include "metro_gen.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void write_harmony(FILE *f, const char *ch) {
  if (!ch || strcmp(ch, "--") == 0 || !*ch)
    return;
  char root = ch[0];
  int alter = 0, pos = 1;
  if (ch[1] == '#') {
    alter = 1;
    pos = 2;
  } else if (ch[1] == 'b') {
    alter = -1;
    pos = 2;
  }

  const char *kind = "major";
  if (strncmp(ch + pos, "m7", 2) == 0)
    kind = "minor-seventh";
  else if (ch[pos] == 'm')
    kind = "minor";
  else if (ch[pos] == '7')
    kind = "dominant";

  fprintf(f, "      <harmony><root><root-step>%c</root-step>", root);
  if (alter != 0)
    fprintf(f, "<root-alter>%d</root-alter>", alter);
  fprintf(f, "</root><kind>%s</kind></harmony>\n", kind);
}

static const char *dur_to_mxml_type(int dur, bool *out_dotted) {
  *out_dotted = (dur == 12 || dur == 6 || dur == 3);
  if (dur >= 16)
    return "whole";
  if (dur >= 8)
    return "half";
  if (dur >= 4)
    return "quarter";
  if (dur >= 2)
    return "eighth";
  return "16th";
}

bool bass_mxml_export(const char *xml_path, const char *folder) {
  int tot_16th = bass_score_get_total_sixteenths();
  int n_beats = metro_get_total_beats();
  if (!xml_path || tot_16th <= 0)
    return false;

  FILE *f = fopen(xml_path, "w");
  if (!f)
    return false;

  SongMeta meta = {0};
  if (folder && *folder)
    library_get_meta(folder, &meta);
  double default_bpm =
      (*meta.bpm && atof(meta.bpm) > 0.0) ? atof(meta.bpm) : 120.0;

  fprintf(f,
          "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
          "<!DOCTYPE score-partwise PUBLIC \"-//Recordare//DTD MusicXML 3.1 "
          "Partwise//EN\" \"http://musicxml.org\">\n"
          "<score-partwise version=\"3.1\">\n"
          "  <work><work-title>%s</work-title></work>\n"
          "  <identification><creator "
          "type=\"composer\">%s</creator></identification>\n"
          "  <part-list><score-part id=\"P1\"><part-name>Electric "
          "Bass</part-name></score-part></part-list>\n"
          "  <part id=\"P1\">\n",
          *meta.title ? meta.title : "Bass Transcription",
          *meta.band ? meta.band : (*meta.author ? meta.author : ""));

  static const char *STEPS[12] = {"C", "C", "D", "D", "E", "F",
                                  "F", "G", "G", "A", "A", "B"};
  static const int ALTERS[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};

  char last_printed_chord[32] = "--";
  double last_emitted_bpm = -1.0;
  int total_bars = (tot_16th + 15) / 16;

  for (int bar = 0; bar < total_bars; bar++) {
    fprintf(f, "    <measure number=\"%d\">\n", bar + 1);
    if (bar == 0) {
      fprintf(
          f,
          "      <attributes>\n"
          "        <divisions>4</divisions>\n"
          "        <time><beats>4</beats><beat-type>4</beat-type></time>\n"
          "        <staves>2</staves>\n"
          "        <clef number=\"1\"><sign>F</sign><line>4</line></clef>\n"
          "        <clef number=\"2\"><sign>TAB</sign><line>5</line></clef>\n"
          "        <staff-details number=\"2\">\n"
          "          <staff-lines>4</staff-lines>\n"
          "          <staff-tuning "
          "line=\"1\"><tuning-step>E</tuning-step><tuning-octave>1</"
          "tuning-octave></staff-tuning>\n"
          "          <staff-tuning "
          "line=\"2\"><tuning-step>A</tuning-step><tuning-octave>1</"
          "tuning-octave></staff-tuning>\n"
          "          <staff-tuning "
          "line=\"3\"><tuning-step>D</tuning-step><tuning-octave>2</"
          "tuning-octave></staff-tuning>\n"
          "          <staff-tuning "
          "line=\"4\"><tuning-step>G</tuning-step><tuning-octave>2</"
          "tuning-octave></staff-tuning>\n"
          "        </staff-details>\n"
          "        "
          "<transpose><diatonic>0</diatonic><chromatic>0</"
          "chromatic><octave-change>-1</octave-change></transpose>\n"
          "      </attributes>\n");
    }

    // Calcola il tempo reale di questa misura dai timestamp dei beat per
    // evitare qualsiasi deriva nel playback
    double bar_bpm = default_bpm;
    int b0 = bar * 4;
    int b1 = b0 + 4;
    if (b1 < n_beats) {
      size_t p0 = metro_get_beat_pos(b0);
      size_t p1 = metro_get_beat_pos(b1);
      if (p1 > p0) {
        double bar_sec = (double)(p1 - p0) / 44100.0;
        double calc = 240.0 / bar_sec; // 4 beat / bar_sec * 60
        if (calc > 40.0 && calc < 240.0)
          bar_bpm = calc;
      }
    }

    if (bar == 0) {
      fprintf(f,
              "      <direction "
              "placement=\"above\"><direction-type><metronome><beat-unit>"
              "quarter</beat-unit><per-minute>%d</per-minute></metronome></"
              "direction-type><sound tempo=\"%.2f\"/></direction>\n",
              (int)llround(bar_bpm), bar_bpm);
      last_emitted_bpm = bar_bpm;
    } else if (fabs(bar_bpm - last_emitted_bpm) >= 0.15) {
      // Aggiorna silenziosamente la tempo-map per MuseScore senza sporcare la
      // grafica con testo extra
      fprintf(f,
              "      "
              "<direction><direction-type><words></words></"
              "direction-type><sound tempo=\"%.2f\"/></direction>\n",
              bar_bpm);
      last_emitted_bpm = bar_bpm;
    }

    // Voce 1 (Rigo 1: Pentagramma in Chiave di Basso)
    for (int i = 0; i < 16; i++) {
      int idx = bar * 16 + i;
      if (idx >= tot_16th)
        break;
      if (i == 0 || i == 8) {
        int b_idx = bar * 4 + (i / 4);
        if (b_idx < n_beats) {
          const char *ch = metro_get_beat_chord(b_idx);
          if (ch && strcmp(ch, "--") != 0 &&
              strcmp(ch, last_printed_chord) != 0) {
            write_harmony(f, ch);
            snprintf(last_printed_chord, sizeof(last_printed_chord), "%s", ch);
          }
        }
      }
      BassNote n = bass_score_get_note(idx);
      if (!n.is_attack || n.duration <= 0)
        continue;

      bool dotted = false;
      const char *mtype = dur_to_mxml_type(n.duration, &dotted);
      fprintf(f, "      <note>\n");
      if (n.midi < 0) {
        fprintf(f,
                "        "
                "<rest/><duration>%d</duration><voice>1</voice><type>%s</"
                "type>%s<staff>1</staff>\n",
                n.duration, mtype, dotted ? "<dot/>" : "");
      } else {
        int pc = n.midi % 12;
        int written_oct = n.midi / 12;
        fprintf(f,
                "        <pitch><step>%s</step>%s<octave>%d</octave></pitch>\n"
                "        "
                "<duration>%d</duration><voice>1</voice><type>%s</"
                "type>%s<staff>1</staff>\n",
                STEPS[pc], ALTERS[pc] ? "<alter>1</alter>" : "", written_oct,
                n.duration, mtype, dotted ? "<dot/>" : "");
      }
      fprintf(f, "      </note>\n");
    }

    fprintf(f, "      <backup><duration>16</duration></backup>\n");

    // Voce 2 (Rigo 2: Tablatura a 4 corde)
    for (int i = 0; i < 16; i++) {
      int idx = bar * 16 + i;
      if (idx >= tot_16th)
        break;
      BassNote n = bass_score_get_note(idx);
      if (!n.is_attack || n.duration <= 0)
        continue;

      bool dotted = false;
      const char *mtype = dur_to_mxml_type(n.duration, &dotted);
      fprintf(f, "      <note>\n");
      if (n.midi < 0) {
        fprintf(f,
                "        "
                "<rest/><duration>%d</duration><voice>2</voice><type>%s</"
                "type>%s<staff>2</staff>\n",
                n.duration, mtype, dotted ? "<dot/>" : "");
      } else {
        int pc = n.midi % 12;
        int real_oct = (n.midi / 12) - 1;
        fprintf(f,
                "        <pitch><step>%s</step>%s<octave>%d</octave></pitch>\n"
                "        "
                "<duration>%d</duration><voice>2</voice><type>%s</"
                "type>%s<staff>2</staff>\n"
                "        "
                "<notations><technical><string>%d</string><fret>%d</fret></"
                "technical></notations>\n",
                STEPS[pc], ALTERS[pc] ? "<alter>1</alter>" : "", real_oct,
                n.duration, mtype, dotted ? "<dot/>" : "", n.tab_string + 1,
                n.tab_fret);
      }
      fprintf(f, "      </note>\n");
    }

    fprintf(f, "    </measure>\n");
  }

  fprintf(f, "  </part>\n</score-partwise>\n");
  fclose(f);
  return true;
}
