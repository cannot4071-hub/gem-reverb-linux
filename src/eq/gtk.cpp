#include "../style/gtkkit.hpp"
#include "editor.hpp"

static EqUi *ui;
static GtkWidget *area, *pre, *entry, *status, *knobs[EQ_KNOBS], *vals[EQ_KNOBS], *banks[EQ_BANKS], *panb, *byp;
static bool syncing = false, held = false;
static GtkWidget *pick;
static std::string picks;
static const int TOP = 20, BOTTOM = 18; // room for the band boxes and frequency labels

static void refresh() {
  ui->follow(ui->slot);
  syncing = true;
  Live &m = *ui->link.m;
  std::string names;
  int sel = -1, n = 0;
  for (int s : slotsOf(m, P_EQ)) { names += nodeName(m, s + 1) + "\n"; if (s == ui->slot) sel = n; n++; }
  if (names != picks) {
    picks = names;
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(pick));
    for (int s : slotsOf(m, P_EQ)) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pick), nodeName(m, s + 1).c_str());
  }
  gtk_combo_box_set_active(GTK_COMBO_BOX(pick), sel);
  for (int i = 0; i < EQ_KNOBS; i++) {
    float v = ui->plug().eq[i];
    gtk_range_set_value(GTK_RANGE(knobs[i]), v);
    gtk_label_set_text(GTK_LABEL(vals[i]), eqText(i, v).c_str());
  }
  gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(byp), ui->plug().eqBypass);
  gtk_label_set_text(GTK_LABEL(status), ui->status().c_str());
  syncing = false;
  gtk_widget_queue_draw(area);
}
static void refill() {
  syncing = true;
  gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(pre));
  for (auto &p : ui->list) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pre), p.name.c_str());
  gtk_combo_box_set_active(GTK_COMBO_BOX(pre), ui->find(ui->preset));
  syncing = false;
}
static gboolean draw(GtkWidget *w, cairo_t *c, gpointer) {
  double W = gtk_widget_get_allocated_width(w), H = gtk_widget_get_allocated_height(w), bw = W / EQ_BANDS,
         h = H - TOP - BOTTOM, mid = TOP + h / 2, r = ui->range();
  GdkRGBA ink; GtkStyleContext *style = gtk_widget_get_style_context(w);
  gtk_style_context_get_color(style, gtk_style_context_get_state(style), &ink);
  auto shade = [&](double a) { cairo_set_source_rgba(c, ink.red, ink.green, ink.blue, ink.alpha * a); };
  cairo_set_line_width(c, 1);
  for (int i = -2; i <= 2; i++) { shade(i ? 0.15 : 0.4); cairo_move_to(c, 0, mid + i * h / 4); cairo_line_to(c, W, mid + i * h / 4); cairo_stroke(c); }
  cairo_set_font_size(c, 10);
  for (int b = 0; b < EQ_BANDS; b++) {
    double y = mid - ui->value(b) / r * h / 2, x = b * bw;
    int s = ui->stateOf(b);
    shade(s == EQ_OFF ? 0.05 : 0.2); cairo_rectangle(c, x + 2, std::min(y, mid), bw - 4, std::fabs(y - mid)); cairo_fill(c);
    shade(s == EQ_ON ? 0.8 : 0.3); cairo_rectangle(c, x + 2, y - 2, bw - 4, 4); cairo_fill(c);
    // band box: filled = on, crossed = locked, empty = off
    shade(0.8); cairo_rectangle(c, x + bw / 2 - 5, 5, 10, 10);
    if (s == EQ_ON) cairo_fill(c); else cairo_stroke(c);
    if (s == EQ_LOCKED) { cairo_move_to(c, x + bw / 2 - 5, 5); cairo_rel_line_to(c, 10, 10); cairo_move_to(c, x + bw / 2 + 5, 5); cairo_rel_line_to(c, -10, 10); cairo_stroke(c); }
    if (b % 3 == 2) { shade(0.7); cairo_move_to(c, x, H - 5); cairo_show_text(c, eqHz(b).c_str()); }
  }
  EqTarget t = ui->target(); // the heard curve
  shade(1); cairo_set_line_width(c, 1.5);
    for (int b = 0; b < EQ_BANDS; b++) {
      double v = ui->pan ? (t.db[0][b] - t.db[1][b]) / -24 : std::max(t.db[0][b], t.db[1][b]) / EQ_RANGE;
      cairo_line_to(c, (b + 0.5) * bw, mid - std::max(-1.0, std::min(1.0, v)) * h / 2);
    }
  cairo_stroke(c);
  return TRUE;
}
static void point(double x, double y, bool start) {
  double W = gtk_widget_get_allocated_width(area), h = gtk_widget_get_allocated_height(area) - TOP - BOTTOM;
  int b = std::max(0, std::min(EQ_BANDS - 1, (int)(x / W * EQ_BANDS)));
  float v = (1 - 2 * (y - TOP) / h) * ui->range();
  if (start) ui->press(b, v); else ui->drag(b, v);
  gtk_widget_queue_draw(area);
}
static gboolean down(GtkWidget *, GdkEventButton *e, gpointer) {
  double W = gtk_widget_get_allocated_width(area);
  int b = std::max(0, std::min(EQ_BANDS - 1, (int)(e->x / W * EQ_BANDS)));
  if (e->y < TOP) ui->cycle(b);
  else if (e->button == 3) ui->resetBand(b);
  else if (e->button == 1) { held = true; point(e->x, e->y, true); }
  gtk_widget_queue_draw(area);
  return TRUE;
}
static GtkWidget *button(GtkWidget *box, const char *label, void (*act)()) {
  GtkWidget *b = gtk_button_new_with_label(label);
  g_signal_connect_swapped(b, "clicked", G_CALLBACK(act), NULL);
  gtk_box_pack_start(GTK_BOX(box), b, FALSE, FALSE, 0);
  return b;
}
static std::string chosen(bool save) {
  GtkFileChooserNative *d = gtk_file_chooser_native_new(save ? "Export presets" : "Import presets", NULL,
    save ? GTK_FILE_CHOOSER_ACTION_SAVE : GTK_FILE_CHOOSER_ACTION_OPEN, NULL, NULL);
  if (save) { gtk_file_chooser_set_current_name(GTK_FILE_CHOOSER(d), "eq-presets.json"); gtk_file_chooser_set_do_overwrite_confirmation(GTK_FILE_CHOOSER(d), TRUE); }
  std::string r;
  if (gtk_native_dialog_run(GTK_NATIVE_DIALOG(d)) == GTK_RESPONSE_ACCEPT) {
    gchar *p = gtk_file_chooser_get_filename(GTK_FILE_CHOOSER(d)); r = p; g_free(p);
  }
  g_object_unref(d);
  return r;
}
int main(int argc, char **argv) {
  gtk_init(&argc, &argv);
  EqUi u; ui = &u;
  GtkWidget *win = gemWindow("Gem EQ Linux", 860, 600), *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8),
    *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6), *bar2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6),
    *bar3 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6), *grid = gtk_grid_new();
  pre = gtk_combo_box_text_new(); entry = gtk_entry_new(); status = gtk_label_new(""); area = gtk_drawing_area_new();
  gtk_entry_set_placeholder_text(GTK_ENTRY(entry), "Preset name");
  pick = gtk_combo_box_text_new();
  g_signal_connect(pick, "changed", G_CALLBACK(+[](GtkComboBox *c, gpointer) {
    auto all = slotsOf(*ui->link.m, P_EQ);
    int n = gtk_combo_box_get_active(c);
    if (!syncing && n >= 0 && n < (int)all.size() && ui->follow(all[n])) { refill(); refresh(); } }), NULL);
  gtk_box_pack_start(GTK_BOX(bar2), pick, FALSE, FALSE, 0);
  for (GtkWidget *w : {pre, entry}) gtk_box_pack_start(GTK_BOX(bar), w, FALSE, FALSE, 0);
  button(bar, "Save", [] { ui->save(gtk_entry_get_text(GTK_ENTRY(entry))); refill(); refresh(); });
  button(bar, "Delete", [] { ui->remove(gtk_entry_get_text(GTK_ENTRY(entry))); refill(); refresh(); });
  button(bar, "Import", [] { std::string p = chosen(false); if (!p.empty()) ui->import(p); refill(); refresh(); });
  button(bar, "Export", [] { std::string p = chosen(true); if (!p.empty()) ui->export_(p); refresh(); });
  button(bar, "A/B", [] { ui->flip(); refresh(); });
  button(bar, "Copy to other", [] { ui->copy(); refresh(); });
  byp = gtk_check_button_new_with_label("Bypass"); gtk_box_pack_start(GTK_BOX(bar), byp, FALSE, FALSE, 0);
  g_signal_connect(byp, "toggled", G_CALLBACK(+[](GtkToggleButton *b, gpointer) { ui->plug().eqBypass = gtk_toggle_button_get_active(b); }), NULL);
  for (int k = 0; k < EQ_BANKS; k++) {
    banks[k] = k ? gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(banks[0]), BANKS[k]) : gtk_radio_button_new_with_label(NULL, BANKS[k]);
    gtk_toggle_button_set_mode(GTK_TOGGLE_BUTTON(banks[k]), FALSE);
    gtk_box_pack_start(GTK_BOX(bar2), banks[k], FALSE, FALSE, 0);
  }
  gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(banks[1]), TRUE);
  for (int k = 0; k < EQ_BANKS; k++) g_signal_connect(banks[k], "toggled", G_CALLBACK(+[](GtkToggleButton *b, gpointer k) {
    if (gtk_toggle_button_get_active(b)) { ui->selectBank(GPOINTER_TO_INT(k)); refresh(); } }), GINT_TO_POINTER(k));
  panb = gtk_toggle_button_new_with_label("PAN");
  g_signal_connect(panb, "toggled", G_CALLBACK(+[](GtkToggleButton *b, gpointer) { ui->pan = gtk_toggle_button_get_active(b); refresh(); }), NULL);
  gtk_box_pack_start(GTK_BOX(bar2), panb, FALSE, FALSE, 6);
  GtkWidget *mode = gtk_combo_box_text_new();
  for (auto n : DRAWS) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(mode), n);
  gtk_combo_box_set_active(GTK_COMBO_BOX(mode), 0);
  g_signal_connect(mode, "changed", G_CALLBACK(+[](GtkComboBox *c, gpointer) { ui->mode = gtk_combo_box_get_active(c); }), NULL);
  gtk_box_pack_start(GTK_BOX(bar3), mode, FALSE, FALSE, 0);
  button(bar3, "Flat", [] { ui->flat(); refresh(); });
  button(bar3, "Random", [] { ui->random(); refresh(); });
  button(bar3, "Interpolate 1-8", [] { ui->interpolate(); refresh(); });
  GtkWidget *an = gtk_button_new_with_label("Analyze (hold)");
  g_signal_connect(an, "pressed", G_CALLBACK(+[](GtkButton *, gpointer) { ui->analyze(true); refresh(); }), NULL);
  g_signal_connect(an, "released", G_CALLBACK(+[](GtkButton *, gpointer) { ui->analyze(false); refresh(); }), NULL);
  gtk_box_pack_start(GTK_BOX(bar3), an, FALSE, FALSE, 0);
  gtk_widget_set_size_request(area, 620, 220);
  gtk_widget_add_events(area, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_BUTTON1_MOTION_MASK);
  g_signal_connect(area, "draw", G_CALLBACK(draw), NULL);
  g_signal_connect(area, "button-press-event", G_CALLBACK(down), NULL);
  g_signal_connect(area, "button-release-event", G_CALLBACK(+[](GtkWidget *, GdkEventButton *, gpointer) -> gboolean { held = false; refresh(); return TRUE; }), NULL);
  g_signal_connect(area, "motion-notify-event", G_CALLBACK(+[](GtkWidget *, GdkEventMotion *e, gpointer) -> gboolean { if (held) point(e->x, e->y, false); return TRUE; }), NULL);
  gtk_grid_set_column_spacing(GTK_GRID(grid), 8);
  for (int i = 0; i < EQ_KNOBS; i++) {
    knobs[i] = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, EQK[i].lo, EQK[i].hi, EQK[i].step);
    gtk_scale_set_draw_value(GTK_SCALE(knobs[i]), FALSE);
    gtk_widget_set_hexpand(knobs[i], TRUE);
    vals[i] = gtk_label_new(""); gtk_label_set_width_chars(GTK_LABEL(vals[i]), 10);
    int x = i % 2 * 3, y = i / 2;
    gtk_grid_attach(GTK_GRID(grid), gtk_label_new(EQK[i].name), x, y, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), knobs[i], x + 1, y, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), vals[i], x + 2, y, 1, 1);
    g_signal_connect(knobs[i], "value-changed", G_CALLBACK(+[](GtkRange *r, gpointer p) {
      int i = GPOINTER_TO_INT(p);
      if (syncing) return;
      ui->knob(i, gtk_range_get_value(r));
      gtk_label_set_text(GTK_LABEL(vals[i]), eqText(i, ui->plug().eq[i]).c_str());
      gtk_widget_queue_draw(area); }), GINT_TO_POINTER(i));
    g_signal_connect(knobs[i], "button-press-event", G_CALLBACK(+[](GtkWidget *, GdkEventButton *e, gpointer p) -> gboolean {
      if (e->type != GDK_2BUTTON_PRESS) return FALSE;
      ui->resetKnob(GPOINTER_TO_INT(p)); refresh(); return TRUE; }), GINT_TO_POINTER(i));
  }
  for (GtkWidget *w : {bar, bar2, bar3}) gtk_box_pack_start(GTK_BOX(root), w, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(root), area, TRUE, TRUE, 0);
  for (GtkWidget *w : {grid, status}) gtk_box_pack_start(GTK_BOX(root), w, FALSE, FALSE, 0);
  gtk_container_add(GTK_CONTAINER(win), root);
  g_signal_connect(pre, "changed", G_CALLBACK(+[](GtkComboBox *c, gpointer) {
    int n = gtk_combo_box_get_active(c);
    if (syncing || n < 0) return;
    ui->load(n); gtk_entry_set_text(GTK_ENTRY(entry), n < EQ_NFACTORY ? "" : ui->preset.c_str()); refresh(); }), NULL);
  g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
  refill(); refresh();
  g_timeout_add(200, +[](gpointer) -> gboolean { if (!held) refresh(); return TRUE; }, NULL);
  gtk_widget_show_all(win);
  gtk_main();
}
