#include "guitar_mxml.h"
#include "guitar_score.h"
#include "library.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void midi_to_mxml_pitch(int midi, char *step, int *alter, int *octave) {
  static const char STEPS[12] = {'C', 'C', 'D', 'D', 'E', 'F',
                                 'F', 'G', 'G', 'A', 'A', 'B'};
  static const int ALTERS[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0};
  int pc = ((midi % 12) + 12) % 12;
  *step = STEPS[pc];
  *alter = ALTERS[pc];
  *octave = (midi / 12) - 1;
}

static const char *dur_to_mxml_type(int dur, bool *dotted) {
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

static void write_harmony_tag(FILE *f, const char *chord_name) {
  if (!chord_name || strcmp(chord_name, "--") == 0 || !*chord_name)
    return;
  char root = chord_name[0];
  if (root < 'A' || root > 'G')
    return;
  int alter = 0;
  const char *p = chord_name + 1;
  if (*p == '#') {
    alter = 1;
    p++;
  } else if (*p == 'b') {
    alter = -1;
    p++;
  }

  char kind_buf[32] = "major";
  char bass_step = 0;
  int bass_alter = 0;

  char suf[32];
  snprintf(suf, sizeof(suf), "%s", p);
  char *slash = strchr(suf, '/');
  if (slash) {
    *slash = '\0';
    const char *b = slash + 1;
    if (*b >= 'A' && *b <= 'G') {
      bass_step = *b++;
      if (*b == '#')
        bass_alter = 1;
      else if (*b == 'b')
        bass_alter = -1;
    }
  }

  if (strcmp(suf, "m") == 0)
    strcpy(kind_buf, "minor");
  else if (strcmp(suf, "7") == 0)
    strcpy(kind_buf, "dominant");
  else if (strcmp(suf, "m7") == 0)
    strcpy(kind_buf, "minor-seventh");
  else if (strcmp(suf, "maj7") == 0)
    strcpy(kind_buf, "major-seventh");
  else if (strcmp(suf, "sus4") == 0)
    strcpy(kind_buf, "suspended-fourth");
  else if (strcmp(suf, "sus2") == 0)
    strcpy(kind_buf, "suspended-second");
  else if (strcmp(suf, "dim") == 0)
    strcpy(kind_buf, "diminished");
  else if (strcmp(suf, "5") == 0)
    strcpy(kind_buf, "power");

  fprintf(f, "      <harmony>\n");
  fprintf(f, "        <root><root-step>%c</root-step>", root);
  if (alter != 0)
    fprintf(f, "<root-alter>%d</root-alter>", alter);
  fprintf(f, "</root>\n");
  fprintf(f, "        <kind>%s</kind>\n", kind_buf);
  if (bass_step) {
    fprintf(f, "        <bass><bass-step>%c</bass-step>", bass_step);
    if (bass_alter != 0)
      fprintf(f, "<bass-alter>%d</bass-alter>", bass_alter);
    fprintf(f, "</bass>\n");
  }
  fprintf(f, "      </harmony>\n");
}

bool guitar_mxml_export(const char *mxml_path, const char *song_folder,
                        bool is_rhythm) {
  int tot_16th = guitar_score_get_total_sixteenths();
  if (!mxml_path || tot_16th <= 0)
    return false;

  SongMeta meta = {0};
  if (song_folder && *song_folder)
    library_get_meta(song_folder, &meta);
  int bpm = (*meta.bpm && atoi(meta.bpm) > 0) ? atoi(meta.bpm) : 120;

  FILE *f = fopen(mxml_path, "w");
  if (!f)
    return false;

  static const int OPEN_MIDI[6] = {64, 59, 55, 50, 45, 40};

  fprintf(f, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
  fprintf(f, "<!DOCTYPE score-partwise PUBLIC \"-//Recordare//DTD MusicXML 3.1 "
             "Partwise//EN\" \"http://musicxml.org\">\n");
  fprintf(f, "<score-partwise version=\"3.1\">\n");
  fprintf(f, "  <work><work-title>%s (%s)</work-title></work>\n",
          *meta.title ? meta.title : "Trascrizione Chitarra",
          is_rhythm ? "Chitarra Accompagnamento" : "Chitarra Solista");
  fprintf(f,
          "  <part-list><score-part "
          "id=\"P1\"><part-name>%s</part-name></score-part></part-list>\n",
          is_rhythm ? "Rhythm Guitar" : "Lead Guitar");
  fprintf(f, "  <part id=\"P1\">\n");

  int total_bars = (tot_16th + 15) / 16;
  const char *last_ch = "--";

  for (int bar = 0; bar < total_bars; bar++) {
    fprintf(f, "    <measure number=\"%d\">\n", bar + 1);
    if (bar == 0) {
      fprintf(f, "      <attributes>\n");
      fprintf(f, "        <divisions>4</divisions>\n");
      fprintf(f, "        <key><fifths>0</fifths></key>\n");
      fprintf(
          f, "        <time><beats>4</beats><beat-type>4</beat-type></time>\n");
      if (is_rhythm) {
        fprintf(f, "        <clef><sign>TAB</sign><line>5</line></clef>\n");
        fprintf(f, "        <staff-details><staff-lines>6</staff-lines>\n");
      } else {
        fprintf(f, "        <staves>2</staves>\n");
        fprintf(f, "        <clef "
                   "number=\"1\"><sign>G</sign><line>2</"
                   "line><clef-octave-change>-1</clef-octave-change></clef>\n");
        fprintf(f, "        <clef "
                   "number=\"2\"><sign>TAB</sign><line>5</line></clef>\n");
        fprintf(f, "        <staff-details "
                   "number=\"2\"><staff-lines>6</staff-lines>\n");
      }
      fprintf(f, "          <staff-tuning "
                 "line=\"1\"><tuning-step>E</tuning-step><tuning-octave>2</"
                 "tuning-octave></staff-tuning>\n");
      fprintf(f, "          <staff-tuning "
                 "line=\"2\"><tuning-step>A</tuning-step><tuning-octave>2</"
                 "tuning-octave></staff-tuning>\n");
      fprintf(f, "          <staff-tuning "
                 "line=\"3\"><tuning-step>D</tuning-step><tuning-octave>3</"
                 "tuning-octave></staff-tuning>\n");
      fprintf(f, "          <staff-tuning "
                 "line=\"4\"><tuning-step>G</tuning-step><tuning-octave>3</"
                 "tuning-octave></staff-tuning>\n");
      fprintf(f, "          <staff-tuning "
                 "line=\"5\"><tuning-step>B</tuning-step><tuning-octave>3</"
                 "tuning-octave></staff-tuning>\n");
      fprintf(f, "          <staff-tuning "
                 "line=\"6\"><tuning-step>E</tuning-step><tuning-octave>4</"
                 "tuning-octave></staff-tuning>\n");
      fprintf(f, "        </staff-details>\n");
      fprintf(f, "      </attributes>\n");
      fprintf(f,
              "      <direction placement=\"above\"><sound "
              "tempo=\"%d\"/></direction>\n",
              bpm);
    }

    int b_start = bar * 16;
    int b_end = (b_start + 16 < tot_16th) ? (b_start + 16) : tot_16th;
    int written_16th = 0;

    for (int i = b_start; i < b_end;) {
      if ((i - b_start) % 8 == 0) {
        const char *ch = guitar_score_get_bar_chord(i / 8);
        if (ch && strcmp(ch, "--") != 0 && strcmp(ch, last_ch) != 0) {
          write_harmony_tag(f, ch);
          last_ch = ch;
        }
      }

      GuitarSlot sl = is_rhythm ? guitar_score_get_rhythm_slot(i)
                                : guitar_score_get_lead_slot(i);
      int dur = (sl.is_attack && sl.duration > 0) ? sl.duration : 1;
      if (written_16th + dur > 16)
        dur = 16 - written_16th;
      bool dotted = false;
      const char *mtype = dur_to_mxml_type(dur, &dotted);

      if (sl.count <= 0) {
        if (is_rhythm) {
          fprintf(f,
                  "      "
                  "<note><rest/><duration>%d</duration><voice>1</"
                  "voice><type>%s</type>%s</note>\n",
                  dur, mtype, dotted ? "<dot/>" : "");
        } else {
          fprintf(f,
                  "      "
                  "<note><rest/><duration>%d</duration><voice>1</"
                  "voice><type>%s</type>%s<staff>1</staff></note>\n",
                  dur, mtype, dotted ? "<dot/>" : "");
          fprintf(f, "      <backup><duration>%d</duration></backup>\n", dur);
          fprintf(f,
                  "      "
                  "<note><rest/><duration>%d</duration><voice>2</"
                  "voice><type>%s</type>%s<staff>2</staff></note>\n",
                  dur, mtype, dotted ? "<dot/>" : "");
        }
      } else if (is_rhythm) {
        int frets[6];
        guitar_score_get_chord_voicing(sl.chord_name, i / 8, frets);
        int voice_idx = 0;
        for (int str = 5; str >= 0; str--) {
          if (frets[str] < 0)
            continue;
          int midi = OPEN_MIDI[str] + frets[str];
          char step;
          int alter, oct;
          midi_to_mxml_pitch(midi, &step, &alter, &oct);
          fprintf(f, "      <note>\n");
          if (voice_idx > 0)
            fprintf(f, "        <chord/>\n");
          fprintf(f, "        <pitch><step>%c</step>", step);
          if (alter != 0)
            fprintf(f, "<alter>%d</alter>", alter);
          fprintf(f, "<octave>%d</octave></pitch>\n", oct);
          fprintf(f,
                  "        "
                  "<duration>%d</duration><voice>1</voice><type>%s</type>%s\n",
                  dur, mtype, dotted ? "<dot/>" : "");
          fprintf(f,
                  "        "
                  "<notations><technical><string>%d</string><fret>%d</fret></"
                  "technical></notations>\n",
                  str + 1, frets[str]);
          fprintf(f, "      </note>\n");
          voice_idx++;
        }
      } else {
        char step;
        int alter, oct;
        midi_to_mxml_pitch(sl.midi[0], &step, &alter, &oct);
        int str = (sl.tab_string[0] >= 0 && sl.tab_string[0] < 6)
                      ? (sl.tab_string[0] + 1)
                      : 1;
        int fret = (sl.tab_fret[0] >= 0) ? sl.tab_fret[0] : 0;

        fprintf(f, "      <note>\n");
        fprintf(f, "        <pitch><step>%c</step>", step);
        if (alter != 0)
          fprintf(f, "<alter>%d</alter>", alter);
        fprintf(f, "<octave>%d</octave></pitch>\n", oct);
        fprintf(f,
                "        "
                "<duration>%d</duration><voice>1</voice><type>%s</"
                "type>%s<staff>1</staff>\n",
                dur, mtype, dotted ? "<dot/>" : "");
        fprintf(f, "      </note>\n");
        fprintf(f, "      <backup><duration>%d</duration></backup>\n", dur);
        fprintf(f, "      <note>\n");
        fprintf(f, "        %c", step);
        if (alter != 0)
          fprintf(f, "%d", alter);
        fprintf(f, "%d\n", oct);
        fprintf(f, "        %d2%s%s2\n", dur, mtype, dotted ? "" : "");
        fprintf(f, "        %d%d\n", str, fret);
        fprintf(f, "      \n");
      }
      written_16th += dur;
      i += dur;
    }
    if (written_16th < 16) {
      int rem = 16 - written_16th;
      if (is_rhythm) {
        fprintf(f, "      %d116th\n", rem);
      } else {
        fprintf(f, "      %d116th1\n", rem);
        fprintf(f, "      %d\n", rem);
        fprintf(f, "      %d216th2\n", rem);
      }
    }
    fprintf(f, "    \n");
  }
  fprintf(f, "  \n\n");
  fclose(f);
  return true;
}
