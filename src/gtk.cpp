#include <gtk/gtk.h>
#include "remote.hpp"
#include "draw.h"
#include "style/gtkkit.hpp"
static_assert(sizeof(std::atomic<float>) == sizeof(float), "draw.c reads the scope rings directly");

static Remote *audio;
static GtkWidget *byp, *frz, *linkLabel;
static float seen[NP];
static GtkWidget *pick;
static std::string picks;
static bool picking = false;
static GtkWidget *graph, *status, *scales[SIDE], *vals[SIDE], *side, *pre, *entry, *osc, *traces[3];
static ScopeClock scopeClock;
static std::vector<Preset> list;
static GtkWidget *scopeWin;
static AB ab;
static Settings st;
static Preset loaded = FACTORY[0]; // double-click goes back to this

static gboolean draw(GtkWidget *w, cairo_t *cr, gpointer) {
  float v[NP]; for (int i = 0; i < NP; i++) v[i] = audio->p[i];
  GdkRGBA c; GtkStyleContext *s = gtk_widget_get_style_context(w);
  gtk_style_context_get_color(s, gtk_style_context_get_state(s), &c);
  draw_graph(cr, gtk_widget_get_allocated_width(w), gtk_widget_get_allocated_height(w), gtk_widget_get_scale_factor(w),
             v, c.red, c.green, c.blue, c.alpha);
  return TRUE;
}
static void changed(GtkRange *r, gpointer d) {
  int i = GPOINTER_TO_INT(d);
  audio->p[i] = toVal(i, gtk_range_get_value(r));
  gtk_label_set_text(GTK_LABEL(vals[i]), text(i, audio->p[i]).c_str());
  gtk_widget_queue_draw(graph);
}
static gboolean press(GtkWidget *w, GdkEventButton *e, gpointer) {
  if (e->button == 1 && e->type == GDK_2BUTTON_PRESS) g_object_set_data(G_OBJECT(w), "reset", w);
  return FALSE;
}
static gboolean release(GtkWidget *w, GdkEventButton *, gpointer d) { // on release, so no drag can undo it
  if (!g_object_steal_data(G_OBJECT(w), "reset")) return FALSE;
  int i = GPOINTER_TO_INT(d);
  gtk_range_set_value(GTK_RANGE(w), toPos(i, loaded.v[i]));
  audio->p[i] = loaded.v[i]; // exact value, not the slider step
  gtk_label_set_text(GTK_LABEL(vals[i]), text(i, loaded.v[i]).c_str());
  gtk_widget_queue_draw(graph);
  return FALSE;
}
static void preset(GtkComboBox *c, gpointer) {
  int n = gtk_combo_box_get_active(c);
  if (n < 0) return;
  loaded = list[n];
  for (int i = 0; i < SIDE; i++) {
    gtk_range_set_value(GTK_RANGE(scales[i]), toPos(i, list[n].v[i]));
    audio->p[i] = list[n].v[i];
    gtk_label_set_text(GTK_LABEL(vals[i]), text(i, list[n].v[i]).c_str());
  }
  gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(side), list[n].v[SIDE] > 0.5f);
  gtk_entry_set_text(GTK_ENTRY(entry), n < NFACTORY ? "" : list[n].name.c_str());
  gtk_widget_queue_draw(graph);
}
static void setValues(const float *v) { // sliders, labels, side tick and engine
  for (int i = 0; i < SIDE; i++) {
    gtk_range_set_value(GTK_RANGE(scales[i]), toPos(i, v[i]));
    audio->p[i] = v[i];
    gtk_label_set_text(GTK_LABEL(vals[i]), text(i, v[i]).c_str());
  }
  gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(side), v[SIDE] > 0.5f);
  audio->p[SIDE] = v[SIDE] > 0.5f;
  gtk_widget_queue_draw(graph);
}
static void flip(GtkButton *b, gpointer) {
  float v[NP]; for (int i = 0; i < NP; i++) v[i] = audio->p[i];
  ab_flip(&ab, v); setValues(v);
  gtk_button_set_label(b, ab.cur ? "A/B: B" : "A/B: A");
}
static void copySlot(GtkButton *, gpointer) {
  float v[NP]; for (int i = 0; i < NP; i++) v[i] = audio->p[i];
  ab_copy(&ab, v);
  gtk_label_set_text(GTK_LABEL(status), ab.cur ? "Copied B to A" : "Copied A to B");
}
static gboolean remember(GtkWidget *, GdkEvent *, gpointer) { // before the widgets are destroyed
  for (int i = 0; i < NP; i++) st.v[i] = audio->p[i];
  gchar *p = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(pre));
  std::snprintf(st.preset, sizeof st.preset, "%s", p ? p : "");
  g_free(p);
  st.scope_open = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(osc));
  for (int t = 0; t < 3; t++) st.traces[t] = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(traces[t]));
  gtk_window_get_size(GTK_WINDOW(scopeWin), &st.width, &st.height);
  saveState(st);
  return FALSE;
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
static void transfer(GtkButton *b, gpointer out) {
  GtkFileChooserNative *d = gtk_file_chooser_native_new(out ? "Export presets" : "Import presets",
    GTK_WINDOW(gtk_widget_get_toplevel(GTK_WIDGET(b))), out ? GTK_FILE_CHOOSER_ACTION_SAVE : GTK_FILE_CHOOSER_ACTION_OPEN, NULL, NULL);
  GtkFileFilter *json = gtk_file_filter_new();
  gtk_file_filter_set_name(json, "JSON"); gtk_file_filter_add_pattern(json, "*.json");
  gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(d), json);
  if (out) {
    gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(d), "presets.json");
    gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(d), TRUE);
  }
  if (gtk_native_dialog_run(GTK_NATIVE_DIALOG(d)) == GTK_RESPONSE_ACCEPT) {
    gchar *path = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(d));
    std::string msg;
    if (out) msg = exportPresets(path) ? "Presets exported" : "Export failed: save a preset first and check the folder";
    else {
      int n = importPresets(path);
      if (n > 0) refill(""); // knobs stay as they are
      msg = n < 0 ? "Not a valid preset file" : "Imported presets: " + std::to_string(n);
    }
    gtk_label_set_text(GTK_LABEL(status), msg.c_str());
    g_free(path);
  }
  g_object_unref(d);
}
static gboolean drawScope(GtkWidget *w, cairo_t *cr, gpointer) {
  Scope &s = *audio->scope;
  int on[3]; for (int t = 0; t < 3; t++) on[t] = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(traces[t]));
  draw_scope(cr, gtk_widget_get_allocated_width(w), gtk_widget_get_allocated_height(w), gtk_widget_get_scale_factor(w),
             s.lo, s.hi, Scope::RING, Scope::COLS, scopeClock.end, on);
  return TRUE;
}
static gboolean animate(GtkWidget *w, GdkFrameClock *frames, gpointer) { // once per screen frame
  static gint64 last = 0;
  gint64 now = gdk_frame_clock_get_frame_time(frames);
  if (scopeClock.advance(audio->scope->pos, (now - last) / 1e6)) gtk_widget_queue_draw(w);
  last = now;
  return G_SOURCE_CONTINUE;
}
// The oscilloscope window is only ever hidden, so its size and ticked traces are kept.
static GtkWidget *scopeWindow() {
  GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL), *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0),
    *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16), *view = gtk_drawing_area_new();
  gtk_window_set_title(GTK_WINDOW(win), "Gem Reverb Linux - Oscilloscope");
  gtk_window_set_icon_name(GTK_WINDOW(win), "audio-card");
  gtk_window_set_default_size(GTK_WINDOW(win), 720, 420);
  gtk_container_set_border_width(GTK_CONTAINER(bar), 6);
  const char *names[3] = {"DRY", "WET", "MIX"};
  for (int t = 0; t < 3; t++) {
    traces[t] = gtk_check_button_new_with_label(names[t]);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(traces[t]), TRUE);
    g_signal_connect_swapped(traces[t], "toggled", G_CALLBACK(gtk_widget_queue_draw), view);
    gtk_box_pack_start(GTK_BOX(bar), traces[t], FALSE, FALSE, 0);
  }
  gtk_widget_set_size_request(view, 320, 180);
  g_signal_connect(view, "draw", G_CALLBACK(drawScope), NULL);
  gtk_widget_add_tick_callback(view, animate, NULL, NULL);
  gtk_box_pack_start(GTK_BOX(root), bar, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(root), view, TRUE, TRUE, 0);
  gtk_container_add(GTK_CONTAINER(win), root);
  gtk_widget_show_all(root);
  // closing it just unticks "Oscilloscope" in the main window
  g_signal_connect(win, "delete-event", G_CALLBACK(+[](GtkWidget *, GdkEvent *, gpointer) -> gboolean {
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(osc), FALSE); return TRUE; }), NULL);
  return win;
}
// The list of reverbs in the patch; moves to another one when asked or when this one is removed
static void choose(int want) {
  Live &m = *audio->link.m;
  const bool moved = audio->follow(want);
  std::string names;
  int sel = -1, i = 0;
  for (int s : slotsOf(m, P_REVERB)) { names += nodeName(m, s + 1) + "\n"; if (s == audio->slot) sel = i; i++; }
  picking = true;
  if (names != picks) {
    picks = names;
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(pick));
    for (int s : slotsOf(m, P_REVERB)) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pick), nodeName(m, s + 1).c_str());
  }
  gtk_combo_box_set_active(GTK_COMBO_BOX(pick), sel);
  picking = false;
  if (moved) {
    audio->read(loaded.v); audio->read(seen); setValues(loaded.v); ab_init(&ab, loaded.v);
    gtk_combo_box_set_active(GTK_COMBO_BOX(pre), -1);
  }
}
// Follow what Gem DJ and other Reverb windows are doing
static gboolean watch(gpointer) {
  choose(audio->slot);
  float v[NP]; audio->read(v);
  if (std::memcmp(v, seen, sizeof v)) { std::memcpy(seen, v, sizeof v); setValues(v); }
  gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(byp), *audio->bypass);
  gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(frz), *audio->freeze);
  gtk_label_set_text(GTK_LABEL(linkLabel), toolStatus(audio->link, audio->slot, P_REVERB).c_str());
  return TRUE;
}

int main(int argc, char **argv) {
  gtk_init(&argc, &argv);
  Remote a; audio = &a;
  GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL), *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
  gtk_window_set_title(GTK_WINDOW(win), "Gem Reverb Linux");
  gtk_window_set_icon_name(GTK_WINDOW(win), "audio-card");
  gtk_window_set_default_size(GTK_WINDOW(win), 720, 520);
  gtk_container_set_border_width(GTK_CONTAINER(win), 10);
  gtk_container_add(GTK_CONTAINER(win), root);
  GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8), *bar2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8),
    *save = gtk_button_new_with_label("Save"), *del = gtk_button_new_with_label("Delete"), *imp = gtk_button_new_with_label("Import"), *exp = gtk_button_new_with_label("Export"),
    *abBtn = gtk_button_new_with_label("A/B: A"), *cpy = gtk_button_new_with_label("Copy to other");
  byp = gtk_check_button_new_with_label("Bypass"); frz = gtk_check_button_new_with_label("Freeze");
  pre = gtk_combo_box_text_new(); entry = gtk_entry_new();
  osc = gtk_check_button_new_with_label("Oscilloscope");
  side = gtk_check_button_new_with_label("Process side signal");
  gtk_entry_set_placeholder_text(GTK_ENTRY(entry), "Preset name");
  for (GtkWidget *w : {pre, entry, save, del, imp, exp}) gtk_box_pack_start(GTK_BOX(bar), w, FALSE, FALSE, 0);
  for (GtkWidget *w : {side, byp, osc, frz, abBtn, cpy}) gtk_box_pack_start(GTK_BOX(bar2), w, FALSE, FALSE, 0);
  pick = gtk_combo_box_text_new();
  gtk_box_pack_end(GTK_BOX(bar2), pick, FALSE, FALSE, 0);
  g_signal_connect(pick, "changed", G_CALLBACK(+[](GtkComboBox *c, gpointer) {
    auto all = slotsOf(*audio->link.m, P_REVERB);
    int n = gtk_combo_box_get_active(c);
    if (!picking && n >= 0 && n < (int)all.size()) choose(all[n]); }), NULL);
  for (GtkWidget *w : {bar, bar2}) gtk_box_pack_start(GTK_BOX(root), w, FALSE, FALSE, 0);
  graph = gtk_drawing_area_new();
  gtk_widget_set_size_request(graph, -1, 100);
  g_signal_connect(graph, "draw", G_CALLBACK(draw), NULL);
  gtk_box_pack_start(GTK_BOX(root), graph, TRUE, TRUE, 0);
  g_signal_connect(osc, "toggled", G_CALLBACK(+[](GtkToggleButton *b, gpointer w) {
    if (gtk_toggle_button_get_active(b)) gtk_window_present(GTK_WINDOW(w)); else gtk_widget_hide(GTK_WIDGET(w)); }), scopeWin = scopeWindow());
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
      g_signal_connect(s, "button-press-event", G_CALLBACK(press), NULL);
      g_signal_connect(s, "button-release-event", G_CALLBACK(release), GINT_TO_POINTER(i));
      g_signal_connect(s, "value-changed", G_CALLBACK(changed), GINT_TO_POINTER(i));
      gtk_grid_attach(GTK_GRID(t), l, 0, i, 1, 1); gtk_grid_attach(GTK_GRID(t), s, 1, i, 1, 1);
      scales[i] = s;
    }
    gtk_container_add(GTK_CONTAINER(frame), t);
    gtk_grid_attach(GTK_GRID(grid), frame, g % 2, g / 2, 1, 1);
  }
  gtk_box_pack_start(GTK_BOX(root), grid, FALSE, FALSE, 0);
  status = gtk_label_new("");
  linkLabel = gtk_label_new("");
  gtk_box_pack_end(GTK_BOX(root), linkLabel, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(root), status, FALSE, FALSE, 0);
  st = loadState();
  audio->read(st.v); // the live values win over the file
  g_signal_connect(pre, "changed", G_CALLBACK(preset), NULL);
  g_signal_connect(side, "toggled", G_CALLBACK(+[](GtkToggleButton *b, gpointer) { audio->p[SIDE] = gtk_toggle_button_get_active(b); }), NULL);
  g_signal_connect(byp, "toggled", G_CALLBACK(+[](GtkToggleButton *b, gpointer) { *audio->bypass = gtk_toggle_button_get_active(b); }), NULL);
  g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
  g_signal_connect(save, "clicked", G_CALLBACK(store), NULL);
  g_signal_connect(del, "clicked", G_CALLBACK(store), GINT_TO_POINTER(1));
  g_signal_connect(imp, "clicked", G_CALLBACK(transfer), NULL);
  g_signal_connect(exp, "clicked", G_CALLBACK(transfer), GINT_TO_POINTER(1));
  g_signal_connect(frz, "toggled", G_CALLBACK(+[](GtkToggleButton *b, gpointer) { *audio->freeze = gtk_toggle_button_get_active(b); }), NULL);
  refill(st.preset);
  setValues(st.v);
  ab_init(&ab, st.v);
  g_signal_connect(abBtn, "clicked", G_CALLBACK(flip), NULL);
  g_signal_connect(cpy, "clicked", G_CALLBACK(copySlot), NULL);
  g_signal_connect(win, "delete-event", G_CALLBACK(remember), NULL);
  audio->read(seen); watch(NULL);
  g_timeout_add(500, watch, NULL);
  gtk_widget_show_all(win);
  for (int t = 0; t < 3; t++) gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(traces[t]), st.traces[t]);
  gtk_window_resize(GTK_WINDOW(scopeWin), st.width, st.height);
  if (st.scope_open || g_getenv("GEM_SCOPE")) gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(osc), TRUE);
  gtk_main();
}
