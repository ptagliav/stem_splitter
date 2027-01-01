CC  = gcc
CXX = g++

UNAME_S := $(shell uname -s)
UNAME_M := $(shell uname -m)

ifeq ($(UNAME_M),aarch64)
    CPU_FLAGS = -mcpu=cortex-a76
endif

ifeq ($(UNAME_S),Darwin)
    EXTRA_INC = -I/opt/homebrew/include -I/usr/local/include
endif

CFLAGS   = -O2 -g $(CPU_FLAGS) $(EXTRA_INC) -Wall
CXXFLAGS = -O2 -g $(CPU_FLAGS) $(EXTRA_INC) -Wall

PREFIX  ?= $(HOME)/.local
BINDIR   = $(PREFIX)/bin
APPDIR   = $(PREFIX)/share/applications
ICONDIR  = $(PREFIX)/share/icons/hicolor/256x256/apps

GTK_CFLAGS = $(shell pkg-config --cflags gtk+-3.0)
GTK_LIBS   = $(shell pkg-config --libs gtk+-3.0)
ST_CFLAGS  = $(shell pkg-config --cflags soundtouch 2>/dev/null)
ST_LIBS    = $(shell pkg-config --libs soundtouch 2>/dev/null || echo "-lSoundTouch")

ifeq ($(OS),Windows_NT)
    EXT = .exe
    CLI_LDFLAGS = $(GTK_LIBS) -lsndfile -lws2_32 -mwindows -lm
    GUI_LDFLAGS = -mwindows -lsndfile $(ST_LIBS) -lws2_32 -lm
    ORT_INC = -I/ucrt64/include/onnxruntime -I./ort/include
    ORT_LIB = -L/ucrt64/lib -L./ort/lib -lonnxruntime
else ifeq ($(UNAME_S),Darwin)
    EXT =
    CLI_LDFLAGS = $(GTK_LIBS) -L/opt/homebrew/lib -L/usr/local/lib -lsndfile -lpthread -lm
    GUI_LDFLAGS = -L/opt/homebrew/lib -L/usr/local/lib -lsndfile $(ST_LIBS) -lpthread -lm
    ORT_INC = -I/opt/homebrew/include/onnxruntime -I/usr/local/include/onnxruntime
    ORT_LIB = -L/opt/homebrew/lib -L/usr/local/lib -lonnxruntime -Wl,-rpath,@executable_path
else
    EXT =
    CLI_LDFLAGS = $(GTK_LIBS) -L/usr/lib/aarch64-linux-gnu -L/usr/lib/x86_64-linux-gnu -lsndfile -ldl -lpthread -lm
    GUI_LDFLAGS = -L/usr/lib/aarch64-linux-gnu -L/usr/lib/x86_64-linux-gnu -lsndfile $(ST_LIBS) -ldl -lpthread -lm
    ORT_INC = -I/usr/local/include
    ORT_LIB = -L/usr/local/lib -lonnxruntime -Wl,-rpath,/usr/lib
endif

CLI_BIN = stem_splitter$(EXT)
GUI_BIN = gui_splitter$(EXT)

C_SRCS = gui.c i18n.c dialogs_ui.c split_dlg.c deck_ui.c pitch_ui.c chord_grid_ui.c \
         lyrics_sync_ui.c lrc_engine.c lyrics_ui.c lyrics_net.c \
         bass_pitch.c bass_score.c bass_glyphs.c bass_draw.c bass_pdf.c bass_mxml.c \
         guitar_pitch.c guitar_score.c guitar_draw.c guitar_pdf.c guitar_mxml.c \
         piano_pitch.c piano_score.c piano_draw.c piano_pdf.c piano_mxml.c \
         vocal_score.c vocal_draw.c vocal_pdf.c vocal_mxml.c \
         drum_score.c drum_draw.c drum_pdf.c drum_mxml.c \
         score_ui.c mixer_ui.c player.c stem_store.c metro_gen.c library.c \
         analyzer_bpm.c analyzer_key.c state.c exporter.c models_ui.c updater.c \
         proc_silent.c net_server.c

C_OBJS = $(C_SRCS:.c=.o)

all: $(CLI_BIN) $(GUI_BIN)

$(CLI_BIN): main.c proc_silent.c net_server.c
	$(CC) $(CFLAGS) $(GTK_CFLAGS) $(ORT_INC) main.c proc_silent.c net_server.c -o $(CLI_BIN) $(CLI_LDFLAGS) $(ORT_LIB)

%.o: %.c
	$(CC) $(CFLAGS) $(GTK_CFLAGS) $(ORT_INC) -c $< -o $@

dsp_stretch.o: dsp_stretch.cpp dsp_stretch.h
	$(CXX) $(CXXFLAGS) $(ST_CFLAGS) -c dsp_stretch.cpp -o dsp_stretch.o

$(GUI_BIN): $(C_OBJS) dsp_stretch.o
	$(CXX) $(C_OBJS) dsp_stretch.o -o $(GUI_BIN) $(GTK_LIBS) $(GUI_LDFLAGS) $(ORT_LIB)

android-about:
	./add_about.sh

install: all
	mkdir -p $(BINDIR) $(APPDIR) $(ICONDIR)
	install -m 755 $(CLI_BIN) $(BINDIR)/$(CLI_BIN)
	install -m 755 $(GUI_BIN) $(BINDIR)/$(GUI_BIN)
	install -m 644 stem_splitter.png $(ICONDIR)/stem_splitter.png
	install -m 644 stem_splitter.desktop $(APPDIR)/stem_splitter.desktop
	-gtk-update-icon-cache -f -t $(PREFIX)/share/icons/hicolor 2>/dev/null || true
	-update-desktop-database $(APPDIR) 2>/dev/null || true

uninstall:
	rm -f $(BINDIR)/$(CLI_BIN) $(BINDIR)/$(GUI_BIN) $(APPDIR)/stem_splitter.desktop $(ICONDIR)/stem_splitter.png
	-gtk-update-icon-cache -f -t $(PREFIX)/share/icons/hicolor 2>/dev/null || true
	-update-desktop-database $(APPDIR) 2>/dev/null || true

clean:
	rm -f stem_splitter gui_splitter stem_splitter.exe gui_splitter.exe *.o

.PHONY: all android-about install uninstall clean
