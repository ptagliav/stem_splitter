#include "lyrics_net.h"
#include "player.h"
#include <glib.h>
#include <stdbool.h>
#include <stdio.h>

static char *run_fetch(const char *artist, const char *title, bool want_synced) {
    if (!title || !*title) return NULL;
    int target_dur = (int)player_get_duration();

    const char *py_script =
        "import sys, re, urllib.parse, urllib.request, json\n"
        "a = sys.argv[1].encode('utf-8', 'ignore').decode('utf-8').strip()\n"
        "t = sys.argv[2].encode('utf-8', 'ignore').decode('utf-8').strip()\n"
        "sync_mode = (sys.argv[3] == '1')\n"
        "target_dur = int(sys.argv[4])\n"
        "t = re.sub(r'^\\d+\\s*[-._)]\\s*', '', t)\n"
        "t = re.sub(r'\\s*[\\[(].*?[\\])]', '', t).strip()\n"
        "host = 'https://' + 'lrclib.net'\n"
        "EN_WORDS = {'the','and','you','we','can','be','to','of','in','for','with','on','my','is','it'}\n"
        "def is_english(txt):\n"
        "    words = re.findall(r'[a-z]+', txt.lower())\n"
        "    return sum(1 for w in words if w in EN_WORDS) >= 3\n"
        "def get_json(u):\n"
        "    req = urllib.request.Request(u, headers={'User-Agent': 'CassetteStemDeck/1.0'})\n"
        "    with urllib.request.urlopen(req, timeout=8) as r:\n"
        "        return json.loads(r.read().decode('utf-8', 'ignore'))\n"
        "def pick_best(items):\n"
        "    valid = []\n"
        "    for x in items:\n"
        "        txt = (x.get('syncedLyrics') if sync_mode else x.get('plainLyrics')) or x.get('syncedLyrics') or x.get('plainLyrics') or ''\n"
        "        txt = txt.strip()\n"
        "        if not txt: continue\n"
        "        if sync_mode and '[' not in txt: continue\n"
        "        if a and a.lower() not in (x.get('artistName') or '').lower(): continue\n"
        "        dur = int(x.get('duration') or 0)\n"
        "        diff = abs(dur - target_dur) if (target_dur > 0 and dur > 0) else 999\n"
        "        valid.append((diff, not is_english(txt), txt))\n"
        "    valid.sort(key=lambda item: (item[1], item[0]))\n"
        "    return valid[0][2] if valid else ''\n"
        "queries = []\n"
        "if a:\n"
        "    queries.append(host + '/api/search?' + urllib.parse.urlencode({'artist_name': a, 'track_name': t}))\n"
        "    queries.append(host + '/api/get?' + urllib.parse.urlencode({'artist_name': a, 'track_name': t}))\n"
        "queries.append(host + '/api/search?' + urllib.parse.urlencode({'q': f'{a} {t}'.strip()}))\n"
        "queries.append(host + '/api/search?' + urllib.parse.urlencode({'q': t}))\n"
        "for u in queries:\n"
        "    try:\n"
        "        d = get_json(u)\n"
        "        items = d if isinstance(d, list) else [d]\n"
        "        txt = pick_best(items)\n"
        "        if txt:\n"
        "            print(txt)\n"
        "            sys.exit(0)\n"
        "    except Exception: pass\n"
        "if not sync_mode and a:\n"
        "    try:\n"
        "        ovh = 'https://' + 'api.lyrics.ovh/v1/' + urllib.parse.quote(a) + '/' + urllib.parse.quote(t)\n"
        "        txt = get_json(ovh).get('lyrics', '').strip()\n"
        "        if txt: print(txt); sys.exit(0)\n"
        "    except Exception: pass\n"
        "sys.exit(1)\n";

    char dur_str[16];
    snprintf(dur_str, sizeof(dur_str), "%d", target_dur);
    gchar *out = NULL;
    gint status = 0;
    const char *argv[] = {"python3", "-c", py_script, artist ? artist : "", title, want_synced ? "1" : "0", dur_str, NULL};

    if (g_spawn_sync(NULL, (gchar **)argv, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_STDERR_TO_DEV_NULL,
                     NULL, NULL, &out, NULL, &status, NULL) && status == 0 && out && *out) {
        return out;
    }
    g_free(out);
    return NULL;
}

char *lyrics_net_fetch(const char *artist, const char *title)        { return run_fetch(artist, title, false); }
char *lyrics_net_fetch_synced(const char *artist, const char *title) { return run_fetch(artist, title, true); }
