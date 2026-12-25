CC  = gcc
CXX = g++
UNAME_M := $(shell uname -m)
ifeq ($(UNAME_M),aarch64)
    CPU_FLAGS = -mcpu=cortex-a76
endif
CFLAGS   = -O2 -g $(CPU_FLAGS) -Wall
CXXFLAGS = -O2 -g $(CPU_FLAGS) -Wall


PREFIX  ?= $(HOME)/.local
BINDIR   = $(PREFIX)/bin
APPDIR   = $(PREFIX)/share/applications

GTK_CFLAGS = $(shell pkg-config --cflags gtk+-3.0 libpulse-simple)
GTK_LIBS   = $(shell pkg-config --libs gtk+-3.0 libpulse-simple)

C_SRCS = gui.c dialogs_ui.c split_dlg.c deck_ui.c pitch_ui.c chord_grid_ui.c \
         lyrics_sync_ui.c lrc_engine.c lyrics_ui.c lyrics_net.c \
         bass_pitch.c bass_score.c bass_score_ui.c bass_glyphs.c bass_draw.c bass_pdf.c bass_mxml.c \
         mixer_ui.c player.c stem_store.c metro_gen.c library.c \
         analyzer_bpm.c analyzer_key.c state.c exporter.c

C_OBJS = $(C_SRCS:.c=.o)

all: stem_splitter gui_splitter

stem_splitter: main.c
	$(CC) $(CFLAGS) main.c -o stem_splitter -lsndfile -lonnxruntime -lm

%.o: %.c
	$(CC) $(CFLAGS) $(GTK_CFLAGS) -c $< -o $@

dsp_stretch.o: dsp_stretch.cpp dsp_stretch.h
	$(CXX) $(CXXFLAGS) -c dsp_stretch.cpp -o dsp_stretch.o

gui_splitter: $(C_OBJS) dsp_stretch.o
	$(CXX) -rdynamic $(C_OBJS) dsp_stretch.o -o gui_splitter $(GTK_LIBS) -lsndfile -lSoundTouch -lpthread -lm

install: all
	mkdir -p $(BINDIR) $(APPDIR)
	install -m 755 stem_splitter $(BINDIR)/stem_splitter
	install -m 755 gui_splitter $(BINDIR)/gui_splitter
	install -m 644 stem_splitter.desktop $(APPDIR)/stem_splitter.desktop
	-update-desktop-database $(APPDIR) 2>/dev/null || true

uninstall:
	rm -f $(BINDIR)/stem_splitter $(BINDIR)/gui_splitter $(APPDIR)/stem_splitter.desktop

clean:
	rm -f stem_splitter gui_splitter *.o

.PHONY: all install uninstall clean

