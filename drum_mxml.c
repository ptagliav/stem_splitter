#include "drum_mxml.h"
#include "drum_score.h"
#include "library.h"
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

static void write_drum_note(FILE *f, char step, int oct, const char *inst_id,
                            bool is_x, int dur, const char *tname, bool dotted,
                            bool is_chord) {
  fputs("      <note>", f);
  if (is_chord)
    fputs("<chord/>", f);
  fprintf(f,
          "<unpitched><display-step>%c</display-step>"
          "<display-octave>%d</display-octave></unpitched>",
          step, oct);
  fprintf(f, "<duration>%d</duration><instrument id=\"%s\"/>", dur, inst_id);
  fprintf(f, "<voice>1</voice><type>%s</type>%s", tname,
          dotted ? "<dot/>" : "");
  if (is_x)
    fputs("<notehead>x</notehead>", f);
  fputs("</note>\n", f);
}

bool drum_mxml_export(const char *mxml_path, const char *song_title) {
  int tot_16th = drum_score_get_total_sixteenths();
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
  write_xml_escaped(f, (song_title && *song_title) ? song_title : "Batteria");
  fputs("</work-title></work>\n", f);
  fputs("  <part-list>\n"
        "    <score-part id=\"P1\">\n"
        "      <part-name>Drumset</part-name>\n"
        "      <score-instrument id=\"P1-I36\"><instrument-name>Kick "
        "Drum</instrument-name></score-instrument>\n"
        "      <score-instrument id=\"P1-I38\"><instrument-name>Snare "
        "Drum</instrument-name></score-instrument>\n"
        "      <score-instrument id=\"P1-I42\"><instrument-name>Closed "
        "Hi-Hat</instrument-name></score-instrument>\n"
        "      <midi-instrument "
        "id=\"P1-I36\"><midi-channel>10</midi-channel><midi-unpitched>36</"
        "midi-unpitched></midi-instrument>\n"
        "      <midi-instrument "
        "id=\"P1-I38\"><midi-channel>10</midi-channel><midi-unpitched>38</"
        "midi-unpitched></midi-instrument>\n"
        "      <midi-instrument "
        "id=\"P1-I42\"><midi-channel>10</midi-channel><midi-unpitched>42</"
        "midi-unpitched></midi-instrument>\n"
        "    </score-part>\n"
        "  </part-list>\n",
        f);
  fputs("  <part id=\"P1\">\n", f);

  int total_bars = (tot_16th + 15) / 16;
  for (int bar = 0; bar < total_bars; bar++) {
    fprintf(f, "    <measure number=\"%d\">\n", bar + 1);
    if (bar == 0) {
      fputs("      <attributes>\n"
            "        <divisions>4</divisions>\n"
            "        <key><fifths>0</fifths></key>\n"
            "        <time><beats>4</beats><beat-type>4</beat-type></time>\n"
            "        <clef><sign>percussion</sign><line>2</line></clef>\n"
            "      </attributes>\n",
            f);
      fprintf(f,
              "      <direction placement=\"above\"><sound "
              "tempo=\"%d\"/></direction>\n",
              bpm);
    }

    for (int s16 = 0; s16 < 16; s16++) {
      int idx = bar * 16 + s16;
      if (idx >= tot_16th)
        break;
      DrumSlot sl = drum_score_get_slot(idx);
      if (!sl.is_attack || sl.duration <= 0)
        continue;

      bool dotted = false;
      const char *tname = dur_to_xml_type(sl.duration, &dotted);

      if (!sl.kick && !sl.snare && !sl.hihat) {
        fprintf(f,
                "      <note><rest/><duration>%d</duration><voice>1</voice>"
                "<type>%s</type>%s</note>\n",
                sl.duration, tname, dotted ? "<dot/>" : "");
        continue;
      }

      bool first = true;
      if (sl.kick) {
        write_drum_note(f, 'F', 4, "P1-I36", false, sl.duration, tname, dotted,
                        !first);
        first = false;
      }
      if (sl.snare) {
        write_drum_note(f, 'C', 5, "P1-I38", false, sl.duration, tname, dotted,
                        !first);
        first = false;
      }
      if (sl.hihat) {
        write_drum_note(f, 'G', 5, "P1-I42", true, sl.duration, tname, dotted,
                        !first);
        first = false;
      }
    }
    fputs("    </measure>\n", f);
  }

  fputs("  </part>\n</score-partwise>\n", f);
  fclose(f);
  return true;
}
