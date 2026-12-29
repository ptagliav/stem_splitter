// vocal_mxml.c
#include "library.h"
#include "vocal_mxml.h"
#include "vocal_score.h"
#include <stdio.h>
#include <stdlib.h>

static void midi_to_xml_pitch(int midi, char *step, int *alter, int *octave) {
  static const char STEPS[12] = {'C', 'C', 'D', 'D', 'E', 'F',
                                 'F', 'G', 'G', 'A', 'A', 'B'};
  static const int ALTERS[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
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

bool vocal_mxml_export(const char *mxml_path, const char *song_title) {
  int tot_16th = vocal_score_get_total_sixteenths();
  if (tot_16th <= 0 || !mxml_path)
    return false;

  FILE *f = fopen(mxml_path, "w");
  if (!f)
    return false;

  SongMeta meta = {0};
  if (song_title && *song_title)
    library_get_meta(song_title, &meta);
  int bpm = (meta.bpm[0] && atoi(meta.bpm) > 0) ? atoi(meta.bpm) : 120;

  fputs("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<!DOCTYPE score-partwise PUBLIC \"-//Recordare//DTD MusicXML 3.1 "
        "Partwise//EN\" \"http://musicxml.org\">\n"
        "<score-partwise version=\"3.1\">\n"
        "  <part-list><score-part id=\"P1\"><part-name>Voce</part-name>"
        "</score-part></part-list>\n"
        "  <part id=\"P1\">\n",
        f);

  int total_bars = (tot_16th + 15) / 16;
  for (int bar = 0; bar < total_bars; bar++) {
    fprintf(f, "    <measure number=\"%d\">\n", bar + 1);
    if (bar == 0) {
      fprintf(f,
              "      <attributes><divisions>4</divisions><time><beats>4</beats>"
              "<beat-type>4</beat-type></time>"
              "<clef><sign>G</sign><line>2</line>"
              "<clef-octave-change>-1</clef-octave-change></clef>"
              "</attributes>\n"
              "      <direction placement=\"above\"><sound tempo=\"%d\"/>"
              "</direction>\n",
              bpm);
    }
    for (int s16 = 0; s16 < 16; s16++) {
      int idx = bar * 16 + s16;
      if (idx >= tot_16th)
        break;
      VocalSlot sl = vocal_score_get_slot(idx);
      if (!sl.is_attack || sl.duration <= 0)
        continue;
      bool dotted = false;
      const char *tname = dur_to_xml_type(sl.duration, &dotted);
      if (sl.midi < 0) {
        fprintf(f,
                "      <note><rest/><duration>%d</duration><type>%s</type>%s"
                "</note>\n",
                sl.duration, tname, dotted ? "<dot/>" : "");
      } else {
        char step = 'C';
        int alter = 0, oct = 4;
        midi_to_xml_pitch(sl.midi, &step, &alter, &oct);
        fprintf(f, "      <note><pitch><step>%c</step>", step);
        if (alter)
          fprintf(f, "<alter>%d</alter>", alter);
        fprintf(f,
                "<octave>%d</octave></pitch><duration>%d</duration>"
                "<type>%s</type>%s</note>\n",
                oct, sl.duration, tname, dotted ? "<dot/>" : "");
      }
    }
    fputs("    </measure>\n", f);
  }
  fputs("  </part>\n</score-partwise>\n", f);
  fclose(f);
  return true;
}
