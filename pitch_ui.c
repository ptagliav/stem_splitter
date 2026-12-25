#include "pitch_ui.h"
#include "player.h"
#include <stdio.h>

static GtkWidget *s_vel, *s_pitch, *l_vel, *l_pitch;

static void update_labels(float vel, float pitch) {
    char buf[32];
    if (GTK_IS_LABEL(l_vel)) {
        snprintf(buf, sizeof(buf), "Vel: %.0f%%", vel);
        gtk_label_set_text(GTK_LABEL(l_vel), buf);
    }
    if (GTK_IS_LABEL(l_pitch)) {
        snprintf(buf, sizeof(buf), "Pitch: %+.0f st", pitch);
        gtk_label_set_text(GTK_LABEL(l_pitch), buf);
    }
}

void pitch_sync_ui(float vel, float pitch) {
    if (GTK_IS_RANGE(s_vel))   gtk_range_set_value(GTK_RANGE(s_vel), vel);
    if (GTK_IS_RANGE(s_pitch)) gtk_range_set_value(GTK_RANGE(s_pitch), pitch);
    update_labels(vel, pitch);
}

static void on_vel_chg(GtkRange *r, gpointer d) {
    float v = (float)gtk_range_get_value(r);
    player_set_tempo(v);
    update_labels(v, player_get_pitch());
}

static void on_pitch_chg(GtkRange *r, gpointer d) {
    float p = (float)gtk_range_get_value(r);
    player_set_pitch(p);
    update_labels(player_get_tempo(), p);
}

static void on_step_vel(GtkButton *b, gpointer delta_ptr) {
    if (!GTK_IS_RANGE(s_vel)) return;
    double nv = gtk_range_get_value(GTK_RANGE(s_vel)) + (double)(intptr_t)delta_ptr;
    if (nv < 50.0) nv = 50.0;
    if (nv > 150.0) nv = 150.0;
    gtk_range_set_value(GTK_RANGE(s_vel), nv);
}

static void on_step_pitch(GtkButton *b, gpointer delta_ptr) {
    if (!GTK_IS_RANGE(s_pitch)) return;
    double np = gtk_range_get_value(GTK_RANGE(s_pitch)) + (double)(intptr_t)delta_ptr;
    if (np < -12.0) np = -12.0;
    if (np > 12.0) np = 12.0;
    gtk_range_set_value(GTK_RANGE(s_pitch), np);
}

static void on_reset_dsp(GtkButton *b, gpointer d) {
    pitch_sync_ui(100.0f, 0.0f);
    player_set_tempo(100.0f);
    player_set_pitch(0.0f);
}

static GtkWidget *sbtn(const char *txt, GCallback cb, int delta) {
    GtkWidget *b = gtk_button_new_with_label(txt);
    gtk_style_context_add_class(gtk_widget_get_style_context(b), "step-btn");
    g_signal_connect(b, "clicked", cb, (gpointer)(intptr_t)delta);
    return b;
}

GtkWidget *pitch_create_widget(void) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);

    l_vel = gtk_label_new("Vel: 100%");
    gtk_widget_set_size_request(l_vel, 76, -1);
    s_vel = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 50.0, 150.0, 1.0);
    gtk_range_set_value(GTK_RANGE(s_vel), 100.0);
    gtk_scale_set_draw_value(GTK_SCALE(s_vel), FALSE);
    g_signal_connect(s_vel, "value-changed", G_CALLBACK(on_vel_chg), NULL);

    l_pitch = gtk_label_new("Pitch: +0 st");
    gtk_widget_set_size_request(l_pitch, 86, -1);
    s_pitch = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, -12.0, 12.0, 1.0);
    gtk_range_set_value(GTK_RANGE(s_pitch), 0.0);
    gtk_scale_set_draw_value(GTK_SCALE(s_pitch), FALSE);
    g_signal_connect(s_pitch, "value-changed", G_CALLBACK(on_pitch_chg), NULL);

    GtkWidget *b_rst = gtk_button_new_with_label("Reset");
    gtk_style_context_add_class(gtk_widget_get_style_context(b_rst), "step-btn");
    g_signal_connect(b_rst, "clicked", G_CALLBACK(on_reset_dsp), NULL);

    gtk_box_pack_start(GTK_BOX(box), l_vel, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), sbtn("-5%", G_CALLBACK(on_step_vel), -5), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), s_vel, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), sbtn("+5%", G_CALLBACK(on_step_vel), 5), FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(box), l_pitch, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), sbtn("-1", G_CALLBACK(on_step_pitch), -1), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), s_pitch, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(box), sbtn("+1", G_CALLBACK(on_step_pitch), 1), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), b_rst, FALSE, FALSE, 0);

    return box;
}

