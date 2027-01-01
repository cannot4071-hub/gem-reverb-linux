#include <gtk/gtk.h>
#include "core.hpp"

static Audio *audio;
static GtkWidget *graph, *status, *scales[SIDE], *vals[SIDE], *side, *pre, *entry;
static std::vector<Preset> list;

static gboolean draw(GtkWidget *w, cairo_t *cr, gpointer) {
  int W = gtk_widget_get_allocated_width(w), H = gtk_widget_get_allocated_height(w);
  float v[NP]; for (int i = 0; i < NP; i++) v[i] = audio->p[i];
  GdkRGBA c; GtkStyleContext *s = gtk_widget_get_style_context(w);
  gtk_style_context_get_color(s, gtk_style_context_get_state(s), &c);
  gdk_cairo_set_source_rgba(cr, &c);
  float span = std::max(1.f, v[PRE] / 1000 + v[DEC]);
  for (int x = 0; x < W; x += 4) cairo_rectangle(cr, x, H, 2, -H * shape(v, span * x / W));
  cairo_fill(cr);
  return TRUE;
}
static void changed(GtkRange *r, gpointer d) {
  int i = GPOINTER_TO_INT(d);
  audio->p[i] = toVal(i, gtk_range_get_value(r));
  gtk_label_set_text(GTK_LABEL(vals[i]), text(i, audio->p[i]).c_str());
  gtk_widget_queue_draw(graph);
}
static void preset(GtkComboBox *c, gpointer) {
  int n = gtk_combo_box_get_active(c);
  if (n < 0) return;
  for (int i = 0; i < SIDE; i++) {
    gtk_range_set_value(GTK_RANGE(scales[i]), toPos(i, list[n].v[i]));
    audio->p[i] = list[n].v[i];
    gtk_label_set_text(GTK_LABEL(vals[i]), text(i, list[n].v[i]).c_str());
  }
  gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(side), list[n].v[SIDE] > 0.5f);
  gtk_entry_set_text(GTK_ENTRY(entry), n < NFACTORY ? "" : list[n].name.c_str());
  gtk_widget_queue_draw(graph);
}
static void refill(const std::string &name) {
  list = presets();
  gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(pre));
  int sel = -1;
  for (size_t i = 0; i < list.size(); i++) {
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pre), list[i].name.c_str());
    if (list[i].name == name) sel = i;
  }
  gtk_combo_box_set_active(GTK_COMBO_BOX(pre), sel);
}
static void store(GtkButton *, gpointer del) {
  std::string name = gtk_entry_get_text(GTK_ENTRY(entry));
  float v[NP]; for (int i = 0; i < NP; i++) v[i] = audio->p[i];
  bool ok = storePreset(name, del ? nullptr : v);
  if (ok) refill(del ? "" : name);
  gtk_label_set_text(GTK_LABEL(status), ok ? (del ? "Preset deleted" : "Preset saved") : "Enter a name that is not a built-in preset");
}
static void device(GtkComboBoxText *c, gpointer) {
  gchar *d = gtk_combo_box_text_get_active_text(c);
  if (d) gtk_label_set_text(GTK_LABEL(status), audio->start(d).c_str());
  g_free(d);
}
static gboolean watch(gpointer) {
  if (audio->dead) gtk_label_set_text(GTK_LABEL(status), "Audio stopped: reselect the output");
  return TRUE;
}

int main(int argc, char **argv) {
  gtk_init(&argc, &argv);
  Audio a; audio = &a;
  GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL), *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
  gtk_window_set_title(GTK_WINDOW(win), "Gem Reverb Linux");
  gtk_window_set_icon_name(GTK_WINDOW(win), "audio-card");
  gtk_window_set_default_size(GTK_WINDOW(win), 720, 520);
  gtk_container_set_border_width(GTK_CONTAINER(win), 10);
  gtk_container_add(GTK_CONTAINER(win), root);
  GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8), *bar2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8),
    *byp = gtk_check_button_new_with_label("Bypass"), *frz = gtk_check_button_new_with_label("Freeze"),
    *save = gtk_button_new_with_label("Save"), *del = gtk_button_new_with_label("Delete"), *dev = gtk_combo_box_text_new();
  pre = gtk_combo_box_text_new(); entry = gtk_entry_new();
  side = gtk_check_button_new_with_label("Process side signal");
  gtk_entry_set_placeholder_text(GTK_ENTRY(entry), "Preset name");
  for (GtkWidget *w : {pre, entry, save, del}) gtk_box_pack_start(GTK_BOX(bar), w, FALSE, FALSE, 0);
  for (GtkWidget *w : {side, byp, frz}) gtk_box_pack_start(GTK_BOX(bar2), w, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(bar2), dev, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(bar2), gtk_label_new("Output"), FALSE, FALSE, 0);
  for (GtkWidget *w : {bar, bar2}) gtk_box_pack_start(GTK_BOX(root), w, FALSE, FALSE, 0);
  graph = gtk_drawing_area_new();
  gtk_widget_set_size_request(graph, -1, 100);
  g_signal_connect(graph, "draw", G_CALLBACK(draw), NULL);
  gtk_box_pack_start(GTK_BOX(root), graph, TRUE, TRUE, 0);
  GtkWidget *grid = gtk_grid_new();
  gtk_grid_set_column_spacing(GTK_GRID(grid), 8); gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
  gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);
  for (int g = 0; g < 4; g++) {
    GtkWidget *frame = gtk_frame_new(GROUPS[g]), *t = gtk_grid_new();
    gtk_container_set_border_width(GTK_CONTAINER(t), 6);
    gtk_grid_set_column_spacing(GTK_GRID(t), 8);
    for (int i = GSTART[g]; i < GSTART[g+1]; i++) {
      GtkWidget *l = gtk_label_new(P[i].name), *s = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 1000, 1);
      gtk_widget_set_halign(l, GTK_ALIGN_START);
      gtk_widget_set_hexpand(s, TRUE);
      gtk_scale_set_draw_value(GTK_SCALE(s), FALSE);
      vals[i] = gtk_label_new(text(i, FACTORY[0].v[i]).c_str());
      gtk_label_set_width_chars(GTK_LABEL(vals[i]), 9);
      gtk_label_set_xalign(GTK_LABEL(vals[i]), 1);
      gtk_grid_attach(GTK_GRID(t), vals[i], 2, i, 1, 1);
      gtk_range_set_value(GTK_RANGE(s), toPos(i, FACTORY[0].v[i]));
      g_signal_connect(s, "value-changed", G_CALLBACK(changed), GINT_TO_POINTER(i));
      gtk_grid_attach(GTK_GRID(t), l, 0, i, 1, 1); gtk_grid_attach(GTK_GRID(t), s, 1, i, 1, 1);
      scales[i] = s;
    }
    gtk_container_add(GTK_CONTAINER(frame), t);
    gtk_grid_attach(GTK_GRID(grid), frame, g % 2, g / 2, 1, 1);
  }
  gtk_box_pack_start(GTK_BOX(root), grid, FALSE, FALSE, 0);
  status = gtk_label_new("No output device found");
  gtk_box_pack_start(GTK_BOX(root), status, FALSE, FALSE, 0);
  for (auto &d : outputs()) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(dev), d.c_str());
  g_signal_connect(pre, "changed", G_CALLBACK(preset), NULL);
  g_signal_connect(dev, "changed", G_CALLBACK(device), NULL);
  g_signal_connect(side, "toggled", G_CALLBACK(+[](GtkToggleButton *b, gpointer) { audio->p[SIDE] = gtk_toggle_button_get_active(b); }), NULL);
  g_signal_connect(byp, "toggled", G_CALLBACK(+[](GtkToggleButton *b, gpointer) { audio->bypass = gtk_toggle_button_get_active(b); }), NULL);
  g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
  g_signal_connect(save, "clicked", G_CALLBACK(store), NULL);
  g_signal_connect(del, "clicked", G_CALLBACK(store), GINT_TO_POINTER(1));
  g_signal_connect(frz, "toggled", G_CALLBACK(+[](GtkToggleButton *b, gpointer) { audio->freeze = gtk_toggle_button_get_active(b); }), NULL);
  refill(FACTORY[0].name);
  gtk_combo_box_set_active(GTK_COMBO_BOX(dev), 0);
  g_timeout_add(500, watch, NULL);
  gtk_widget_show_all(win);
  gtk_main();
  a.stop();
}
