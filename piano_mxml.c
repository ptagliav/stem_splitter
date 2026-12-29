#include "library.h"
#include "piano_mxml.h"
#include "piano_score.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void write_xml_escaped(FILE *f, const char *s) {
  if (!s)
    return;
  for (; *s; s++) {
    switch (*s) {
    case '&':
      fputs("&amp;", f);
      break;
    case '<':
      fputs("&lt;", f);
      break;
    case '>':
      fputs("&gt;", f);
      break;
    case '"':
      fputs("&quot;", f);
      break;
    default:
      fputc(*s, f);
      break;
    }
  }
}

static void midi_to_xml_pitch(int midi, char *step, int *alter, int *octave) {
  static const char STEPS[12] = {'C', 'C', 'D', 'D', 'E', 'F',
                                 'F', 'G', 'G', 'A', 'A', 'B'};
  static const int ALTERS[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
  if (midi < 0)
    midi = 0;
  if (midi > 127)
    midi = 127;
  int pc = midi % 12;
  *step = STEPS[pc];
  *alter = ALTERS[pc];
  *octave = (midi / 12) - 1;
}

static const char *dur_to_xml_type(int dur, bool *dotted) {
  *dotted = false;
  switch (dur) {
  case 16:
    return "whole";
  case 12:
    *dotted = true;
    return "half";
  case 8:
    return "half";
  case 6:
    *dotted = true;
    return "quarter";
  case 4:
    return "quarter";
  case 3:
    *dotted = true;
    return "eighth";
  case 2:
    return "eighth";
  default:
    return "16th";
  }
}

bool piano_mxml_export(const char *mxml_path, const char *song_title,
                       bool is_rhythm) {
  int tot_16th = piano_score_get_total_sixteenths();
  if (tot_16th <= 0 || !mxml_path)
    return false;

  FILE *f = fopen(mxml_path, "w");
  if (!f)
    return false;

  SongMeta meta = {0};
  if (song_title && *song_title)
    library_get_meta(song_title, &meta);
  int bpm = (meta.bpm[0] && atoi(meta.bpm) > 0) ? atoi(meta.bpm) : 120;

  fputs("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n", f);
  fputs("<!DOCTYPE score-partwise PUBLIC \"-//Recordare//DTD MusicXML 3.1 "
        "Partwise//EN\" \"http://musicxml.org\">\n",
        f);
  fputs("<score-partwise version=\"3.1\">\n", f);
  fputs("  <work><work-title>", f);
  write_xml_escaped(f, (song_title && *song_title) ? song_title : "Pianoforte");
  fputs("</work-title></work>\n", f);
  fputs("  <part-list>\n    <score-part id=\"P1\">\n      <part-name>", f);
  fputs(is_rhythm ? "Piano (Accompagnamento)" : "Piano (Solista)", f);
  fputs("</part-name>\n    </score-part>\n  </part-list>\n", f);
  fputs("  <part id=\"P1\">\n", f);

  int total_bars = (tot_16th + 15) / 16;
  for (int bar = 0; bar < total_bars; bar++) {
    fprintf(f, "    <measure number=\"%d\">\n", bar + 1);
    if (bar == 0) {
      fputs("      <attributes>\n"
            "        <divisions>4</divisions>\n"
            "        <key><fifths>0</fifths></key>\n"
            "        <time><beats>4</beats><beat-type>4</beat-type></time>\n"
            "        <staves>2</staves>\n"
            "        <clef number=\"1\"><sign>G</sign><line>2</line></clef>\n"
            "        <clef number=\"2\"><sign>F</sign><line>4</line></clef>\n"
            "      </attributes>\n",
            f);
      fprintf(f,
              "      <direction placement=\"above\"><sound "
              "tempo=\"%d\"/></direction>\n",
              bpm);
    }

    // Staff 1: Mano Destra (Violino)
    for (int s16 = 0; s16 < 16; s16++) {
      int idx = bar * 16 + s16;
      if (idx >= tot_16th)
        break;
      PianoSlot sl = is_rhythm ? piano_score_get_rhythm_slot(idx)
                               : piano_score_get_lead_slot(idx);
      if (!sl.rh_is_attack || sl.rh_duration <= 0)
        continue;

      bool dotted = false;
      const char *tname = dur_to_xml_type(sl.rh_duration, &dotted);
      if (sl.rh_count <= 0) {
        fprintf(f,
                "      <note><rest/><duration>%d</duration><voice>1</voice>"
                "<type>%s</type>%s<staff>1</staff></note>\n",
                sl.rh_duration, tname, dotted ? "<dot/>" : "");
      } else {
        for (int v = 0; v < sl.rh_count; v++) {
          char step = 'C';
          int alter = 0, oct = 4;
          midi_to_xml_pitch(sl.rh_midi[v], &step, &alter, &oct);
          fputs("      <note>", f);
          if (v > 0)
            fputs("<chord/>", f);
          fprintf(f, "<pitch><step>%c</step>", step);
          if (alter != 0)
            fprintf(f, "<alter>%d</alter>", alter);
          fprintf(f, "<octave>%d</octave></pitch>", oct);
          fprintf(f,
                  "<duration>%d</duration><voice>1</voice><type>%s</type>%s"
                  "<staff>1</staff></note>\n",
                  sl.rh_duration, tname, dotted ? "<dot/>" : "");
        }
      }
    }

    // Riporta il cursore temporale all'inizio della battuta per la Mano
    // Sinistra
    fputs("      <backup><duration>16</duration></backup>\n", f);

    // Staff 2: Mano Sinistra (Basso)
    for (int s16 = 0; s16 < 16; s16++) {
      int idx = bar * 16 + s16;
      if (idx >= tot_16th)
        break;
      PianoSlot sl = is_rhythm ? piano_score_get_rhythm_slot(idx)
                               : piano_score_get_lead_slot(idx);
      if (!sl.lh_is_attack || sl.lh_duration <= 0)
        continue;

      bool dotted = false;
      const char *tname = dur_to_xml_type(sl.lh_duration, &dotted);
      if (sl.lh_count <= 0) {
        fprintf(f,
                "      <note><rest/><duration>%d</duration><voice>2</voice>"
                "<type>%s</type>%s<staff>2</staff></note>\n",
                sl.lh_duration, tname, dotted ? "<dot/>" : "");
      } else {
        for (int v = 0; v < sl.lh_count; v++) {
          char step = 'C';
          int alter = 0, oct = 3;
          midi_to_xml_pitch(sl.lh_midi[v], &step, &alter, &oct);
          fputs("      <note>", f);
          if (v > 0)
            fputs("<chord/>", f);
          fprintf(f, "<pitch><step>%c</step>", step);
          if (alter != 0)
            fprintf(f, "<alter>%d</alter>", alter);
          fprintf(f, "<octave>%d</octave></pitch>", oct);
          fprintf(f,
                  "<duration>%d</duration><voice>2</voice><type>%s</type>%s"
                  "<staff>2</staff></note>\n",
                  sl.lh_duration, tname, dotted ? "<dot/>" : "");
        }
      }
    }

    fputs("    </measure>\n", f);
  }

  fputs("  </part>\n</score-partwise>\n", f);
  fclose(f);
  return true;
}
