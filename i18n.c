#include "i18n.h"
#include <glib.h>
#include <stdio.h>
#include <string.h>

static AppLang current_lang = LANG_EN;

static const char *TABLE[STR_COUNT][LANG_COUNT] = {
    // Menu principale
    [STR_MENU_BTN] = {"☰ Menu ▾", "☰ Menu ▾", "☰ Menu ▾", "☰ Menú ▾"},
    [STR_MENU_SPLIT] = {"Separazione Nuovo Brano (AI)...",
                        "Split New Song (AI)...",
                        "Séparer un Nouveau Morceau (IA)...",
                        "Separar Nueva Canción (IA)..."},
    [STR_MENU_LIB] = {"Libreria Brani Splittati...", "Split Songs Library...",
                      "Bibliothèque des Morceaux...",
                      "Biblioteca de Canciones..."},
    [STR_MENU_DIR] = {"Percorso Libreria...", "Library Folder...",
                      "Dossier Bibliothèque...", "Carpeta de Biblioteca..."},
    [STR_MENU_CHORDS] = {"Griglia Accordi & Lyrics...",
                         "Chord Grid & Lyrics...",
                         "Grille d'Accords & Paroles...",
                         "Cuadrícula de Acordes y Letra..."},
    [STR_MENU_SCORE] = {"Spartito & Tablatura (AI)...",
                        "Score & Tablature (AI)...",
                        "Partition & Tablature (IA)...",
                        "Partitura y Tablatura (IA)..."},
    [STR_MENU_LYRICS] = {"Editor Testo Brano...", "Song Lyrics Editor...",
                         "Éditeur de Paroles...",
                         "Editor de Letra de Canción..."},
    [STR_MENU_MODELS] = {"Gestione & Download Modelli AI...",
                         "Manage & Download AI Models...",
                         "Gérer & Télécharger Modèles IA...",
                         "Gestionar y Descargar Modelos IA..."},
    [STR_MENU_UPD] = {"Controlla Aggiornamenti App...",
                      "Check for App Updates...",
                      "Vérifier les Mises à Jour...",
                      "Buscar Actualizaciones..."},
    [STR_MENU_ZOOM_IN] = {"Zoom Tracce + (2x..8x)", "Zoom Tracks + (2x..8x)",
                          "Zoom Pistes + (2x..8x)", "Zoom Pistas + (2x..8x)"},
    [STR_MENU_ZOOM_OUT] = {"Zoom Tracce -", "Zoom Tracks -", "Zoom Pistes -",
                           "Zoom Pistas -"},
    [STR_MENU_ZOOM_RST] = {"Zoom Tracce Reset (1x)", "Reset Track Zoom (1x)",
                           "Réinitialiser Zoom (1x)", "Restablecer Zoom (1x)"},
    [STR_MENU_LANG] = {"Lingua / Language", "Language / Lingua",
                       "Langue / Language", "Idioma / Language"},
    [STR_MENU_QUIT] = {"Esci", "Quit", "Quitter", "Salir"},
    [STR_STATUS_SELECT] = {"Seleziona un brano dal menu ☰",
                           "Select a song from the ☰ menu",
                           "Sélectionnez un morceau dans le menu ☰",
                           "Seleccione una canción en el menú ☰"},
    [STR_LANG_CHANGED_MSG] = {"Lingua salvata. Riavvia l'applicazione per "
                              "applicare la traduzione a tutte le finestre.",
                              "Language saved. Restart the application to "
                              "apply the translation to all windows.",
                              "Langue enregistrée. Redémarrez l'application "
                              "pour appliquer la traduction partout.",
                              "Idioma guardado. Reinicie la aplicación para "
                              "aplicar la traducción en todas las ventanas."},

    // Deck (Trasporto & Loop)
    [STR_BTN_START] = {"|◀◀\nINIZIO", "|◀◀\nSTART", "|◀◀\nDÉBUT",
                       "|◀◀\nINICIO"},
    [STR_BTN_REW] = {"◀◀\nREW", "◀◀\nREW", "◀◀\nRECUL", "◀◀\nRETR"},
    [STR_BTN_PLAY] = {"▶\nPLAY", "▶\nPLAY", "▶\nLECTURE", "▶\nPLAY"},
    [STR_BTN_PAUSE] = {"⏸\nPAUSA", "⏸\nPAUSE", "⏸\nPAUSE", "⏸\nPAUSA"},
    [STR_BTN_STOP] = {"⏹\nSTOP", "⏹\nSTOP", "⏹\nSTOP", "⏹\nSTOP"},
    [STR_BTN_FWD] = {"▶▶\nFWD", "▶▶\nFWD", "▶▶\nAVANCE", "▶▶\nAVAN"},
    [STR_BTN_LOOP] = {"🔁\nLOOP", "🔁\nLOOP", "🔁\nBOUCLE", "🔁\nBUCLE"},

    [TIP_BTN_START] =
        {"Torna all'inizio del brano (o al punto IN del Loop)",
         "Return to start of song (or Loop IN point)",
         "Retour au début du morceau (ou au point IN de boucle)",
         "Volver al inicio de la canción (o al punto IN del bucle)"},
    [TIP_BTN_REW] = {"Riavvolgi di 5 secondi", "Rewind 5 seconds",
                     "Reculer de 5 secondes", "Retroceder 5 segundos"},
    [TIP_BTN_PLAY] = {"Avvia la riproduzione audio", "Start audio playback",
                      "Démarrer la lecture audio",
                      "Iniciar la reproducción de audio"},
    [TIP_BTN_PAUSE] = {"Metti in pausa mantenendo la posizione",
                       "Pause playback keeping current position",
                       "Mettre en pause à la position actuelle",
                       "Pausar manteniendo la posición actual"},
    [TIP_BTN_STOP] = {"Ferma la riproduzione e torna all'inizio",
                      "Stop playback and return to start",
                      "Arrêter la lecture et revenir au début",
                      "Detener la reproducción y volver al inicio"},
    [TIP_BTN_FWD] = {"Avanza di 5 secondi", "Fast-forward 5 seconds",
                     "Avancer de 5 secondes", "Avanzar 5 segundos"},
    [TIP_BTN_LOOP] = {"Attiva/Disattiva ripetizione ciclica tra IN e OUT "
                      "(sulle onde: Shift+Click = IN, Click destro = OUT)",
                      "Toggle A-B loop playback (on waveforms: Shift+Click = "
                      "IN, Right-Click = OUT)",
                      "Activer/Désactiver la boucle A-B (sur les ondes : "
                      "Maj+Clic = IN, Clic droit = OUT)",
                      "Activar/Desactivar bucle A-B (en ondas: Mayús+Clic = "
                      "IN, Clic derecho = OUT)"},
    [TIP_BTN_LOOP_RST] = {"Azzera i punti IN e OUT del Loop su tutto il brano",
                          "Reset Loop IN and OUT markers to full song",
                          "Réinitialiser les repères IN et OUT de la boucle",
                          "Restablecer los marcadores IN y OUT del bucle"},
    [TIP_DECK_SLIDER] =
        {"Barra di avanzamento: trascina per spostarti nel brano",
         "Seek bar: drag to jump to any position in the song",
         "Barre de progression : glissez pour naviguer dans le morceau",
         "Barra de progreso: arrastre para desplazarse por la canción"},

    // Pitch & Tempo
    [TIP_TEMPO_MINUS] =
        {"Riduci la velocità di riproduzione (BPM) senza cambiare intonazione",
         "Decrease playback speed (BPM) without changing pitch",
         "Diminuer la vitesse (BPM) sans changer la hauteur",
         "Reducir la velocidad (BPM) sin cambiar el tono"},
    [TIP_TEMPO_PLUS] =
        {"Aumenta la velocità di riproduzione (BPM) senza cambiare intonazione",
         "Increase playback speed (BPM) without changing pitch",
         "Augmenter la vitesse (BPM) sans changer la hauteur",
         "Aumentar la velocidad (BPM) sin cambiar el tono"},
    [TIP_TEMPO_RST] = {"Ripristina la velocità originale (100%)",
                       "Reset playback speed to original (100%)",
                       "Rétablir la vitesse d'origine (100%)",
                       "Restablecer la velocidad original (100%)"},
    [TIP_PITCH_MINUS] =
        {"Abbassa la tonalità di 1 semitono (senza cambiare velocità)",
         "Lower pitch by 1 semitone (without changing speed)",
         "Baisser la tonalité d'un demi-ton (sans changer la vitesse)",
         "Bajar el tono 1 semitono (sin cambiar la velocidad)"},
    [TIP_PITCH_PLUS] =
        {"Alza la tonalità di 1 semitono (senza cambiare velocità)",
         "Raise pitch by 1 semitone (without changing speed)",
         "Monter la tonalité d'un demi-ton (sans changer la vitesse)",
         "Subir el tono 1 semitono (sin cambiar la velocidad)"},
    [TIP_PITCH_RST] = {"Ripristina l'intonazione originale (0 semitoni)",
                       "Reset pitch to original (0 semitones)",
                       "Rétablir la tonalité d'origine (0 demi-ton)",
                       "Restablecer el tono original (0 semitonos)"},

    // Mixer
    [TIP_MIXER_SOLO] = {"Solo (S): ascolta solo questa traccia isolata",
                        "Solo (S): listen to this track isolated",
                        "Solo (S) : écouter uniquement cette piste",
                        "Solo (S): escuchar solo esta pista aislada"},
    [TIP_MIXER_MUTE] = {"Mute (M): silenzia questa traccia",
                        "Mute (M): silence this track",
                        "Muet (M) : couper le son de cette piste",
                        "Silenciar (M): silenciar esta pista"},
    [TIP_MIXER_SCORE] = {"Apri lo Spartito & Tablatura AI di questo strumento",
                         "Open AI Score & Tablature for this instrument",
                         "Ouvrir la Partition & Tablature IA de cet instrument",
                         "Abrir Partitura y Tablatura IA de este instrumento"},
    [TIP_MIXER_VOL] = {"Regola il volume di questa traccia (0% - 150%)",
                       "Adjust track volume (0% - 150%)",
                       "Régler le volume de cette piste (0% - 150%)",
                       "Ajustar el volumen de esta pista (0% - 150%)"},
    [TIP_MIXER_MASTER] = {"Regola il volume generale di uscita (0% - 150%)",
                          "Adjust overall master output volume (0% - 150%)",
                          "Régler le volume principal de sortie (0% - 150%)",
                          "Ajustar el volumen general de salida (0% - 150%)"},

    [TIP_MIXER_WAVE] =
        {"Click: Sposta testina | Shift+Click: Inizio Loop (IN) | Click "
         "Destro: Fine Loop (OUT) | Rotellina: Zoom | Ctrl+Trascina: Pan",
         "Click: Seek | Shift+Click: Loop Start (IN) | Right-Click: Loop End "
         "(OUT) | Wheel: Zoom | Ctrl+Drag: Pan",
         "Clic : Position | Maj+Clic : Début Boucle (IN) | Clic Droit : Fin "
         "Boucle (OUT) | Molette : Zoom | Ctrl+Glisser : Pan",
         "Clic: Posición | Mayús+Clic: Inicio Bucle (IN) | Clic Derecho: Fin "
         "Bucle (OUT) | Rueda: Zoom | Ctrl+Arrastrar: Pan"},
    // Spartito Unificato (score_ui)
    [STR_SCORE_WIN_TITLE] = {"Spartito & Tablatura (AI)",
                             "Score & Tablature (AI)",
                             "Partition & Tablature (IA)",
                             "Partitura y Tablatura (IA)"},
    [STR_SCORE_TRACK_LBL] = {"Traccia:", "Track:", "Piste :", "Pista:"},
    [STR_SCORE_MODE_LBL] = {"Modalità:", "Mode:", "Mode :", "Modo:"},
    [STR_SCORE_MODE_LEAD] = {"Solista", "Lead / Solo", "Soliste", "Solista"},
    [STR_SCORE_MODE_RHYTHM] = {"Accompagnamento", "Rhythm / Chords",
                               "Accompagnement", "Acompañamiento"},
    [STR_SCORE_BTN_REANALYZE] = {"Ricalcola AI", "Re-analyze AI",
                                 "Recalculer IA", "Recalcular IA"},
    [STR_SCORE_BTN_MXML] = {"Esporta MusicXML...", "Export MusicXML...",
                            "Exporter MusicXML...", "Exportar MusicXML..."},
    [STR_SCORE_BTN_PDF] = {"Esporta PDF...", "Export PDF...", "Exporter PDF...",
                           "Exportar PDF..."},
    [STR_SCORE_BTN_QUIT] = {"Chiudi", "Close", "Fermer", "Cerrar"},
    [TIP_SCORE_TRACK] = {"Scegli lo strumento di cui visualizzare lo spartito",
                         "Select the instrument score to display",
                         "Choisissez l'instrument dont afficher la partition",
                         "Seleccione el instrumento para ver su partitura"},
    [TIP_SCORE_MODE] =
        {"Scegli tra linea melodica Solista o Accompagnamento/Accordi",
         "Switch between Lead melody or Rhythm/Chords accompaniment",
         "Choisir entre mélodie Soliste ou Accompagnement/Accords",
         "Elegir entre melodía Solista o Acompañamiento/Acordes"},
    [TIP_SCORE_REANALYZE] =
        {"Riesegui l'analisi neurale AI sulla traccia corrente",
         "Re-run AI neural transcription on current track",
         "Relancer l'analyse neurale IA sur la piste actuelle",
         "Volver a ejecutar el análisis neuronal IA en esta pista"},
    [TIP_SCORE_MXML] =
        {"Esporta lo spartito in formato MusicXML (per MuseScore, Finale, "
         "Sibelius)",
         "Export score as MusicXML (for MuseScore, Finale, Sibelius)",
         "Exporter la partition en MusicXML (pour MuseScore, Finale, Sibelius)",
         "Exportar partitura en MusicXML (para MuseScore, Finale, Sibelius)"},
    [TIP_SCORE_PDF] =
        {"Genera e apri lo spartito impaginato in PDF (4 misure per rigo)",
         "Generate and open formatted PDF sheet music (4 bars per line)",
         "Générer et ouvrir la partition PDF (4 mesures par portée)",
         "Generar y abrir la partitura en PDF (4 compases por línea)"},
    [TIP_SCORE_QUIT] = {"Chiudi la finestra dello spartito",
                        "Close the score window",
                        "Fermer la fenêtre de partition",
                        "Cerrar la ventana de partitura"},
    // Libreria Brani (dialogs_ui)
    [STR_LIB_WIN_TITLE] = {"Libreria Brani Splittati", "Split Songs Library",
                           "Bibliothèque des Morceaux",
                           "Biblioteca de Canciones"},
    [STR_LIB_BTN_EXPORT] = {"Esporta Mix", "Export Mix", "Exporter Mix",
                            "Exportar Mezcla"},
    [STR_LIB_BTN_EDIT] = {"Modifica dati", "Edit Info", "Modifier Infos",
                          "Editar Datos"},
    [STR_LIB_BTN_DEL] = {"Elimina", "Delete", "Supprimer", "Eliminar"},
    [STR_LIB_BTN_QUIT] = {"Chiudi", "Close", "Fermer", "Cerrar"},
    [TIP_LIB_EXPORT] = {"Esporta il mix personalizzato (con volumi, mute, "
                        "velocità e pitch attuali) in WAV/MP3",
                        "Export custom mix (with current volumes, mutes, speed "
                        "and pitch) to WAV/MP3",
                        "Exporter le mixage personnalisé (volumes, muets, "
                        "vitesse et hauteur actuels)",
                        "Exportar la mezcla personalizada (volúmenes, "
                        "silencios, velocidad y tono actuales)"},
    [TIP_LIB_EDIT] =
        {"Modifica titolo, artista, BPM e tonalità del brano selezionato",
         "Edit title, artist, BPM and musical key of selected song",
         "Modifier le titre, l'artiste, le BPM et la tonalité du morceau",
         "Editar título, artista, BPM y tonalidad de la canción seleccionada"},
    [TIP_LIB_DEL] =
        {"Elimina definitivamente il brano e le sue tracce dalla libreria",
         "Permanently delete the selected song and its stems from library",
         "Supprimer définitivement le morceau et ses pistes de la bibliothèque",
         "Eliminar permanentemente la canción y sus pistas de la biblioteca"},
    [TIP_LIB_QUIT] = {"Chiudi la finestra della libreria",
                      "Close the library window",
                      "Fermer la fenêtre de la bibliothèque",
                      "Cerrar la ventana de la biblioteca"},
    [TIP_LIB_LIST] = {"Clicca su un brano per caricarlo nel mixer e nel player",
                      "Click on a song to load it into the mixer and player",
                      "Cliquez sur un morceau pour le charger dans le mixeur",
                      "Haga clic en una canción para cargarla en el mezclador"},
    // Separazione AI (split_dlg)
    [STR_SPLIT_WIN_TITLE] = {"Separazione Nuovo Brano (AI)",
                             "Split New Song (AI)",
                             "Séparer un Nouveau Morceau (IA)",
                             "Separar Nueva Canción (IA)"},
    [STR_SPLIT_CHOOSER] = {"Scegli brano", "Choose audio file",
                           "Choisir un fichier audio",
                           "Elegir archivo de audio"},
    [STR_SPLIT_BTN_RUN] = {"Separa", "Split", "Séparer", "Separar"},
    [STR_SPLIT_BTN_PAUSE] = {"Pausa", "Pause", "Pause", "Pausa"},
    [STR_SPLIT_BTN_RESUME] = {"Riprendi", "Resume", "Reprendre", "Reanudar"},
    [STR_SPLIT_BTN_QUIT] = {"Chiudi", "Close", "Fermer", "Cerrar"},
    [STR_SPLIT_LBL_STEMS] = {"Tracce:", "Stems:", "Pistes :", "Pistas:"},
    [STR_SPLIT_STEMS_4] = {"4 Tracce (Drums, Bass, Other, Vocals)",
                           "4 Stems (Drums, Bass, Other, Vocals)",
                           "4 Pistes (Drums, Bass, Other, Vocals)",
                           "4 Pistas (Drums, Bass, Other, Vocals)"},
    [STR_SPLIT_STEMS_6] = {"6 Tracce (+ Guitar, Piano)",
                           "6 Stems (+ Guitar, Piano)",
                           "6 Pistes (+ Guitar, Piano)",
                           "6 Pistas (+ Guitar, Piano)"},
    [STR_SPLIT_LBL_QUAL] = {"Precisione:", "Quality:", "Précision :",
                            "Precisión:"},
    [STR_SPLIT_QUAL_FAST] = {"Veloce (FP16)", "Fast (FP16)", "Rapide (FP16)",
                             "Rápido (FP16)"},
    [STR_SPLIT_QUAL_STD] = {"Standard (FP32)", "Standard (FP32)",
                            "Standard (FP32)", "Estándar (FP32)"},
    [STR_SPLIT_QUAL_MAX] = {"Massima (Fine-Tuned)", "Maximum (Fine-Tuned)",
                            "Maximale (Fine-Tuned)", "Máxima (Fine-Tuned)"},
    [STR_SPLIT_WAIT_MSG] = {"In attesa di un brano", "Waiting for a song",
                            "En attente d'un morceau", "Esperando una canción"},
    [TIP_SPLIT_CHOOSER] =
        {"Seleziona il file audio (MP3, WAV, FLAC, OGG, M4A) da separare",
         "Select the audio file (MP3, WAV, FLAC, OGG, M4A) to separate",
         "Sélectionnez le fichier audio (MP3, WAV, FLAC, OGG, M4A) à séparer",
         "Seleccione el archivo de audio (MP3, WAV, FLAC, OGG, M4A) a separar"},
    [TIP_SPLIT_RUN] =
        {"Avvia la separazione delle tracce con intelligenza artificiale",
         "Start AI stem separation", "Démarrer la séparation des pistes par IA",
         "Iniciar la separación de pistas con IA"},
    [TIP_SPLIT_PAUSE] = {"Metti in pausa o riprendi il processo di separazione",
                         "Pause or resume the separation process",
                         "Mettre en pause ou reprendre la séparation",
                         "Pausar o reanudar el proceso de separación"},
    [TIP_SPLIT_QUIT] =
        {"Chiudi la finestra (annulla se la separazione è in corso)",
         "Close window (cancels if separation is running)",
         "Fermer la fenêtre (annule si la séparation est en cours)",
         "Cerrar ventana (cancela si la separación está en curso)"},
    [TIP_SPLIT_STEMS] =
        {"Scegli tra 4 tracce classiche o 6 tracce (aggiunge Chitarra e "
         "Pianoforte)",
         "Choose between 4 classic stems or 6 stems (adds Guitar and Piano)",
         "Choisissez entre 4 pistes classiques ou 6 pistes (ajoute Guitare et "
         "Piano)",
         "Elija entre 4 pistas clásicas o 6 pistas (añade Guitarra y Piano)"},
    [TIP_SPLIT_QUAL] =
        {"Veloce (FP16) è consigliato su Raspberry Pi; Standard/Massima "
         "offrono maggiore precisione su PC potenti",
         "Fast (FP16) is recommended on Raspberry Pi; Standard/Maximum offer "
         "higher precision on fast PCs",
         "Rapide (FP16) est recommandé sur Raspberry Pi ; Standard/Maximale "
         "offrent plus de précision",
         "Rápido (FP16) se recomienda en Raspberry Pi; Estándar/Máxima ofrecen "
         "mayor precisión"},
    // Gestione Modelli AI (models_ui)
    [STR_MOD_WIN_TITLE] = {"Gestione & Aggiornamento Modelli AI",
                           "Manage & Update AI Models",
                           "Gérer & Mettre à Jour les Modèles IA",
                           "Gestionar y Actualizar Modelos IA"},
    [STR_MOD_BTN_REC] =
        {"Scarica Set Consigliato (4+6 Tracce + Metronomo + Spartiti)",
         "Download Recommended Set (4+6 Stems + Metronome + Scores)",
         "Télécharger le Pack Recommandé (4+6 Pistes + Métronome + Partitions)",
         "Descargar Pack Recomendado (4+6 Pistas + Metrónomo + Partituras)"},
    [STR_MOD_BTN_CHECK] = {"Verifica Aggiornamenti Modelli",
                           "Check Model Updates",
                           "Vérifier Mises à Jour Modèles",
                           "Verificar Actualizaciones de Modelos"},
    [STR_MOD_BTN_DL] = {"Scarica", "Download", "Télécharger", "Descargar"},
    [STR_MOD_BTN_REINST] = {"Reinstalla", "Reinstall", "Réinstaller",
                            "Reinstalar"},
    [STR_MOD_BTN_CLOSE] = {"Chiudi", "Close", "Fermer", "Cerrar"},
    [STR_MOD_READY_MSG] = {"Pronto (cartella: onnx_out/)",
                           "Ready (folder: onnx_out/)",
                           "Prêt (dossier : onnx_out/)",
                           "Listo (carpeta: onnx_out/)"},
    [TIP_MOD_REC] = {"Scarica automaticamente tutti i modelli essenziali per "
                     "separazione, metronomo e spartiti",
                     "Automatically download all essential models for "
                     "separation, metronome and scores",
                     "Télécharger automatiquement tous les modèles essentiels "
                     "(séparation, métronome, partitions)",
                     "Descargar automáticamente todos los modelos esenciales "
                     "(separación, metrónomo, partituras)"},
    [TIP_MOD_CHECK] =
        {"Controlla su Hugging Face se sono disponibili versioni aggiornate "
         "dei modelli installati",
         "Check Hugging Face for updated versions of installed models",
         "Vérifier sur Hugging Face si des versions plus récentes sont "
         "disponibles",
         "Comprobar en Hugging Face si hay versiones actualizadas de los "
         "modelos instalados"},
    [TIP_MOD_DL] = {"Scarica o reinstalla questo singolo modello neurale ONNX",
                    "Download or reinstall this single ONNX neural model",
                    "Télécharger ou réinstaller ce modèle neuronal ONNX",
                    "Descargar o reinstalar este modelo neuronal ONNX"},
    [TIP_MOD_CLOSE] = {"Chiudi la finestra di gestione modelli",
                       "Close the model manager window",
                       "Fermer la fenêtre de gestion des modèles",
                       "Cerrar la ventana de gestión de modelos"},
    // Griglia Accordi & Lyrics (chord_grid_ui)
    [STR_GRID_WIN_TITLE] = {"Griglia Accordi & Lyrics Sincronizzate",
                            "Chord Grid & Synced Lyrics",
                            "Grille d'Accords & Paroles Synchronisées",
                            "Cuadrícula de Acordes y Letra Sincronizada"},
    [STR_GRID_ROW_PAST] = {"PASSATA", "PAST", "PASSÉE", "PASADA"},
    [STR_GRID_ROW_CUR] = {"CORRENTE", "CURRENT", "ACTUELLE", "ACTUAL"},
    [STR_GRID_ROW_NEXT] = {"FUTURA", "NEXT", "SUIVANTE", "SIGUIENTE"},
    [STR_GRID_BAR_PREFIX] = {"Batt.", "Bar", "Mes.", "Comp."},
    [TIP_GRID_AREA] =
        {"Clicca su qualsiasi movimento (1/4..4/4) per saltare istantaneamente "
         "a quella battuta",
         "Click on any beat (1/4..4/4) to jump instantly to that measure",
         "Cliquez sur un temps (1/4..4/4) pour sauter instantanément à cette "
         "mesure",
         "Haga clic en cualquier tiempo (1/4..4/4) para saltar "
         "instantáneamente a ese compás"},
    // Editor Testo Brano (lyrics_ui)
    [STR_LYR_WIN_TITLE] = {"Testo Brano (Lyrics)", "Song Lyrics Editor",
                           "Paroles du Morceau", "Letra de la Canción"},
    [STR_LYR_PH_ARTIST] = {"Artista / Gruppo", "Artist / Band",
                           "Artiste / Groupe", "Artista / Banda"},
    [STR_LYR_PH_TITLE] = {"Titolo brano", "Song title", "Titre du morceau",
                          "Título de la canción"},
    [STR_LYR_BTN_WEB] = {"Cerca Online", "Search Online", "Chercher en Ligne",
                         "Buscar en Línea"},
    [STR_LYR_BTN_SAVE] = {"Salva", "Save", "Enregistrer", "Guardar"},
    [STR_LYR_BTN_QUIT] = {"Chiudi", "Close", "Fermer", "Cerrar"},
    [STR_LYR_ST_NONE] = {"Nessun brano caricato", "No song loaded",
                         "Aucun morceau chargé", "Ninguna canción cargada"},
    [STR_LYR_ST_READY] = {"Pronto", "Ready", "Prêt", "Listo"},
    [STR_LYR_ST_SEARCHING] = {"Ricerca in corso...", "Searching online...",
                              "Recherche en cours...", "Buscando en línea..."},
    [STR_LYR_ST_DOWNLOADED] = {"Testo scaricato e salvato!",
                               "Lyrics downloaded and saved!",
                               "Paroles téléchargées et enregistrées !",
                               "¡Letra descargada y guardada!"},
    [STR_LYR_ST_NOTFOUND] =
        {"Nessun testo trovato: prova a correggere Artista/Titolo.",
         "No lyrics found: try adjusting Artist/Title.",
         "Aucune parole trouvée : vérifiez Artiste/Titre.",
         "No se encontró letra: intente corregir Artista/Título."},
    [STR_LYR_ST_SAVED] = {"Testo salvato.", "Lyrics saved.",
                          "Paroles enregistrées.", "Letra guardada."},
    [TIP_LYR_ARTIST] =
        {"Inserisci o correggi il nome dell'artista per la ricerca online",
         "Enter or edit the artist name for online search",
         "Entrez ou modifiez le nom de l'artiste pour la recherche",
         "Introduzca o edite el nombre del artista para buscar"},
    [TIP_LYR_TITLE] =
        {"Inserisci o correggi il titolo del brano per la ricerca online",
         "Enter or edit the song title for online search",
         "Entrez ou modifiez le titre du morceau pour la recherche",
         "Introduzca o edite el título de la canción para buscar"},
    [TIP_LYR_WEB] =
        {"Cerca e scarica automaticamente il testo del brano da Internet",
         "Search and automatically download song lyrics from the Internet",
         "Rechercher et télécharger automatiquement les paroles sur Internet",
         "Buscar y descargar automáticamente la letra desde Internet"},
    [TIP_LYR_SAVE] = {"Salva le modifiche al testo su disco",
                      "Save lyrics changes to disk",
                      "Enregistrer les modifications des paroles",
                      "Guardar los cambios de la letra en el disco"},
    [TIP_LYR_QUIT] = {"Salva e chiudi l'editor del testo",
                      "Save and close the lyrics editor",
                      "Enregistrer et fermer l'éditeur de paroles",
                      "Guardar y cerrar el editor de letra"},
    // Sincronizzazione LRC (lyrics_sync_ui)
    [STR_SYNC_BTN_SONGBOOK] = {"Spartito", "Songbook", "Carnet", "Cancionero"},
    [STR_SYNC_BTN_HERE] = {"Qui", "Here", "Ici", "Aquí"},
    [STR_SYNC_ST_DEFAULT] = {"Testo sincronizzato", "Synced lyrics",
                             "Paroles synchronisées", "Letra sincronizada"},
    [STR_SYNC_ST_LRC] = {"LRC sincronizzato", "Synced LRC", "LRC synchronisé",
                         "LRC sincronizado"},
    [STR_SYNC_ST_TXT] = {"Testo caricato", "Lyrics loaded", "Paroles chargées",
                         "Letra cargada"},
    [STR_SYNC_ST_ALIGNED] = {"Allineato al verso selezionato",
                             "Aligned to selected line",
                             "Aligné sur la ligne sélectionnée",
                             "Alineado a la línea seleccionada"},
    [STR_SYNC_ST_NUDGED] = {"Sync regolato", "Sync adjusted", "Synchro ajustée",
                            "Sincronización ajustada"},
    [STR_SYNC_ST_SB_OK] = {"Spartito esportato con successo!",
                           "Songbook exported successfully!",
                           "Carnet exporté avec succès !",
                           "¡Cancionero exportado con éxito!"},
    [STR_SYNC_ST_SB_ERR] = {"Errore esportazione spartito.",
                            "Songbook export error.",
                            "Erreur d'exportation du carnet.",
                            "Error al exportar el cancionero."},
    [TIP_SYNC_SONGBOOK] =
        {"Esporta un file di testo con gli accordi allineati sopra ogni riga "
         "del testo",
         "Export a text file with chords aligned above each lyric line",
         "Exporter un fichier texte avec les accords alignés au-dessus des "
         "paroles",
         "Exportar un archivo de texto con los acordes alineados sobre cada "
         "línea"},
    [TIP_SYNC_HERE] =
        {"Clicca su una riga del testo e premi 'Qui' mentre suona per "
         "sincronizzarla",
         "Click a lyric line and press 'Here' during playback to sync it",
         "Cliquez sur une ligne et appuyez sur 'Ici' pendant la lecture pour "
         "synchroniser",
         "Haga clic en una línea y pulse 'Aquí' durante la reproducción para "
         "sincronizar"},
    [TIP_SYNC_MINUS] = {"Anticipa il testo di 0.5 secondi",
                        "Shift lyrics earlier by 0.5 seconds",
                        "Avancer les paroles de 0,5 seconde",
                        "Adelantar la letra 0,5 segundos"},
    [TIP_SYNC_PLUS] = {"Ritarda il testo di 0.5 secondi",
                       "Delay lyrics by 0.5 seconds",
                       "Retarder les paroles de 0,5 seconde",
                       "Retrasar la letra 0,5 segundos"},
    [TIP_SYNC_TEXT] = {"Clicca per selezionare una riga; doppio clic per "
                       "saltare a quel punto del brano",
                       "Click to select a line; double-click to jump to that "
                       "point in the song",
                       "Cliquez pour sélectionner une ligne ; double-cliquez "
                       "pour sauter à ce passage",
                       "Haga clic para seleccionar una línea; doble clic para "
                       "saltar a ese punto"},
    // Updater (updater.c)
    [STR_UPD_NEW_TITLE] =
        {"È disponibile una nuova versione di stem-split!\n\nVersione "
         "installata: v%s\nNuova release: %s\n\nVuoi aprire la pagina GitHub "
         "per scaricare l'aggiornamento?",
         "A new version of stem-split is available!\n\nInstalled version: "
         "v%s\nNew release: %s\n\nDo you want to open GitHub to download the "
         "update?",
         "Une nouvelle version de stem-split est disponible !\n\nVersion "
         "installée : v%s\nNouvelle version : %s\n\nVoulez-vous ouvrir GitHub "
         "pour télécharger la mise à jour ?",
         "¡Hay una nueva versión de stem-split disponible!\n\nVersión "
         "instalada: v%s\nNueva versión: %s\n\n¿Desea abrir GitHub para "
         "descargar la actualización?"},
    [STR_UPD_UPTODATE_MSG] =
        {"stem-split è già aggiornato all'ultima versione (v%s).",
         "stem-split is already up to date (v%s).",
         "stem-split est déjà à jour avec la dernière version (v%s).",
         "stem-split ya está actualizado a la última versión (v%s)."},
    // Popup attesa modale (dialogs_ui.c)
    [STR_BUSY_TITLE] = {"Elaborazione in corso...", "Processing...",
                        "Traitement en cours...", "Procesando..."},
    [STR_BUSY_LOADING_SONG] =
        {"Caricamento di \"%s\" in corso...\nAttendi, l'applicazione non può "
                               "accettare altri comandi.",
         "Loading \"%s\"...\nPlease wait, the application cannot accept new "
                        "commands.",
         "Chargement de « %s » en cours...\nVeuillez patienter, l'application "
         "ne peut pas accepter d'autres commandes.",
         "Cargando \"%s\""
             "...\nEspere por favor, la aplicación no puede aceptar "
             "nuevos comandos."},
    [STR_BUSY_LOADING_STEMS] =
        {"Caricamento tracce separate e metronomo AI...\nAttendi, "
         "l'applicazione sta lavorando.",
         "Loading separated stems and AI metronome...\nPlease wait while the "
         "application is working.",
         "Chargement des pistes séparées et du métronome IA...\nVeuillez "
         "patienter pendant le traitement.",
         "Cargando pistas separadas y metrónomo IA...\nEspere por favor "
         "mientras la aplicación trabaja."},
    [STR_BUSY_REBUILDING] =
        {"Aggiornamento metronomo e spartiti in corso...\nAttendi il "
         "completamento.",
         "Updating metronome and scores...\nPlease wait until finished.",
         "Mise à jour du métronome et des partitions...\nVeuillez patienter.",
         "Actualizando metrónomo y partituras...\nEspere a que finalice."},
    [STR_BUSY_EXPORTING] = {
        "Esportazione e codifica audio in corso...\nAttendi il completamento.",
        "Exporting and encoding audio...\nPlease wait until finished.",
        "Exportation et encodage audio en cours...\nVeuillez patienter.",
        "Exportando y codificando audio...\nEspere a que finalice."},
    // Esportazione Audio (exporter.c)
    [STR_EXP_WIN_TITLE] = {"Esporta Audio", "Export Audio", "Exporter Audio",
                           "Exportar Audio"},
    [STR_EXP_BTN_CANCEL] = {"_Annulla", "_Cancel", "_Annuler", "_Cancelar"},
    [STR_EXP_BTN_OK] = {"_Esporta...", "_Export...", "_Exporter...",
                        "_Exportar..."},
    [STR_EXP_STEP1] =
        {"1. Seleziona le tracce da includere (con i volumi del mixer):",
         "1. Select tracks to include (with mixer volumes):",
         "1. Sélectionnez les pistes à inclure (avec les volumes du mixeur) :",
         "1. Seleccione las pistas a incluir (con los volúmenes del "
         "mezclador):"},
    [STR_EXP_STEP2] = {"2. Modalità di esportazione:", "2. Export mode:",
                       "2. Mode d'exportation :", "2. Modo de exportación:"},
    [STR_EXP_MODE_MIX] =
        {"File unico (raggruppa le tracce selezionate in un solo mix)",
         "Single file (group selected tracks into one mix)",
         "Fichier unique (regrouper les pistes sélectionnées en un seul mix)",
         "Archivo único (agrupar las pistas seleccionadas en una sola mezcla)"},
    [STR_EXP_MODE_SEP] =
        {"File singoli (salva ogni traccia selezionata in un file separato)",
         "Separate files (save each selected track as an individual file)",
         "Fichiers séparés (enregistrer chaque piste sélectionnée séparément)",
         "Archivos individuales (guardar cada pista seleccionada por "
         "separado)"},
    [STR_EXP_CHK_LOOP] = {"Esporta solo selezione Start -> Stop",
                          "Export Start -> Stop selection only",
                          "Exporter uniquement la sélection Start -> Stop",
                          "Exportar solo la selección Start -> Stop"},
    [STR_EXP_STEP3] = {"3. Formato file:", "3. File format:",
                       "3. Format de fichier :", "3. Formato de archivo:"},
    [STR_EXP_DLG_SAVE] = {"Salva file audio", "Save audio file",
                          "Enregistrer le fichier audio",
                          "Guardar archivo de audio"},
    [STR_EXP_DLG_SAVE_BTN] = {"_Salva", "_Save", "_Enregistrer", "_Guardar"},
    [STR_EXP_DLG_DIR] = {"Seleziona cartella di destinazione",
                         "Select destination folder",
                         "Sélectionner le dossier de destination",
                         "Seleccionar carpeta de destino"},
    [STR_EXP_DLG_DIR_BTN] = {"_Esporta qui", "_Export here", "_Exporter ici",
                             "_Exportar aquí"},
    [STR_EXP_MSG_OK] = {"Esportazione completata con successo!",
                        "Export completed successfully!",
                        "Exportation terminée avec succès !",
                        "¡Exportación completada con éxito!"},
    [STR_EXP_MSG_ERR] = {"Errore durante l'esportazione (verifica ffmpeg).",
                         "Error during export (check ffmpeg).",
                         "Erreur lors de l'exportation (vérifiez ffmpeg).",
                         "Error durante la exportación (verifique ffmpeg)."},

};
static void get_cfg_path(char *buf, size_t len) {
  snprintf(buf, len, "%s/stem_splitter/lang.cfg", g_get_user_config_dir());
}
void i18n_init(void) {
  char path[512];
  get_cfg_path(path, sizeof(path));
  gchar *data = NULL;
  if (g_file_get_contents(path, &data, NULL, NULL)) {
    g_strstrip(data);
    if (strncmp(data, "it", 2) == 0)
      current_lang = LANG_IT;
    else if (strncmp(data, "fr", 2) == 0)
      current_lang = LANG_FR;
    else if (strncmp(data, "es", 2) == 0)
      current_lang = LANG_ES;
    else
      current_lang = LANG_EN;
    g_free(data);
    return;
  }
  const char *const *langs = g_get_language_names();
  current_lang = LANG_EN;
  for (int i = 0; langs && langs[i]; i++) {
    if (strncmp(langs[i], "it", 2) == 0) {
      current_lang = LANG_IT;
      break;
    }
    if (strncmp(langs[i], "fr", 2) == 0) {
      current_lang = LANG_FR;
      break;
    }
    if (strncmp(langs[i], "es", 2) == 0) {
      current_lang = LANG_ES;
      break;
    }
    if (strncmp(langs[i], "en", 2) == 0) {
      current_lang = LANG_EN;
      break;
    }
  }
}
AppLang i18n_get_lang(void) { return current_lang; }
void i18n_set_lang(AppLang lang) {
  if (lang < 0 || lang >= LANG_COUNT)
    return;
  current_lang = lang;
  const char *codes[LANG_COUNT] = {"it", "en", "fr", "es"};
  char dir[512], path[512];
  snprintf(dir, sizeof(dir), "%s/stem_splitter", g_get_user_config_dir());
  g_mkdir_with_parents(dir, 0755);
  get_cfg_path(path, sizeof(path));
  g_file_set_contents(path, codes[lang], -1, NULL);
}
const char *i18n_get(StrId id) {
  if (id < 0 || id >= STR_COUNT)
    return "";
  const char *s = TABLE[id][current_lang];
  return s ? s : TABLE[id][LANG_EN];
}
