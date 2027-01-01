#!/usr/bin/env bash
python3 -c '
import re, sys

p = "android/app/src/main/java/com/ptagliav/stemsplit/ui/MainScreen.kt"
with open(p, "r") as f:
    ms = f.read()

if "showAbout" in ms:
    print("Pulsante Versione & Credits gia presente in MainScreen.kt!")
    sys.exit(0)

ver = "1.0.0"
for path in ["android/app/build.gradle.kts", "updater.c", "gui.c"]:
    try:
        txt = open(path).read()
        m = re.search(r"versionName\s*=\s*\"([^\"]+)\"", txt) or re.search(r"APP_VERSION\s+\"([^\"]+)\"", txt)
        if m:
            ver = m.group(1)
            break
    except Exception:
        pass

ms = ms.replace(
    "var showExport by remember { mutableStateOf(false) }",
    "var showExport by remember { mutableStateOf(false) }\n    var showAbout by remember { mutableStateOf(false) }",
    1
)

about_dlg = f"""    if (showAbout) {{
        AlertDialog(
            onDismissRequest = {{ showAbout = false }},
            containerColor = CardDark,
            title = {{
                Text("Stem Split • v{ver}", color = Color.White, fontWeight = FontWeight.Bold)
            }},
            text = {{
                Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {{
                    Text(
                        "Workstation multitraccia, separazione AI e trascrizione spartiti per Android & Desktop.",
                        color = Color(0xFFC9D1D9),
                        fontSize = 13.sp
                    )
                    HorizontalDivider(color = BorderInactive)
                    Text("Autore: Paolo Tagliavini (ptagliav)", color = Color.White, fontSize = 13.sp, fontWeight = FontWeight.SemiBold)
                    Text("Motore Audio & DSP: C/C++, miniaudio, SoundTouch, libsndfile", color = Color(0xFF8B949E), fontSize = 12.sp)
                    Text("AI Separation & Pitch: ONNX Runtime, HTDemucs, Basic Pitch, Beat This!", color = Color(0xFF8B949E), fontSize = 12.sp)
                    Text("Licenza: MIT Open Source", color = Color(0xFF58A6FF), fontSize = 12.sp)
                }}
            }},
            confirmButton = {{
                TextButton(onClick = {{ showAbout = false }}) {{
                    Text("CHIUDI", color = PlayGreen, fontWeight = FontWeight.Bold)
                }}
            }}
        )
    }}
"""

ms = ms.replace("    if (showExport) {", about_dlg + "\n    if (showExport) {", 1)

target_badge = """            Text(
                text = loadedFolder,
                color = Color(0xFF8B949E),
                fontSize = 11.sp,
                modifier = Modifier.align(Alignment.BottomEnd)
            )"""

info_btn = """            Surface(
                onClick = { showAbout = true },
                color = CardDark.copy(alpha = 0.85f),
                shape = CircleShape,
                modifier = Modifier.align(Alignment.TopEnd).size(28.dp)
            ) {
                Box(contentAlignment = Alignment.Center) {
                    Text("i", color = Color(0xFF58A6FF), fontSize = 14.sp, fontWeight = FontWeight.Bold)
                }
            }

""" + target_badge

assert target_badge in ms, "Target badge non trovato"
ms = ms.replace(target_badge, info_btn, 1)

with open(p, "w") as f:
    f.write(ms)
print(f"Pulsante Versione & Credits (v{ver}) aggiunto in alto a destra!")
'
