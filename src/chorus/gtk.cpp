#include "../style/gtkkit.hpp"
#include "tool.hpp"

static ChorusTool *ui;
static GtkWidget *win, *pick, *power, *level, *type[2], *mono, *speedOn, *levelBox, *status, *scale[CH_N], *val[CH_N];
static bool syncing = false;
static std::string picks;

static void refresh() {
  syncing = true;
  Live &m = *ui->link.m;
  ui->follow(ui->slot);
  std::string names;
  int sel = -1, i = 0;
  for (int s : slotsOf(m, P_CHORUS)) { names += nodeName(m, s + 1) + "\n"; if (s == ui->slot) sel = i; i++; }
  if (names != picks) {
    picks = names;
    gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(pick));
    for (int s : slotsOf(m, P_CHORUS)) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(pick), nodeName(m, s + 1).c_str());
  }
  gtk_combo_box_set_active(GTK_COMBO_BOX(pick), sel);
  gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(power), ui->on(CH_ON));
  gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(level), ui->on(CH_LEVEL));
  gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(type[ui->on(CH_TYPE)]), TRUE);
  gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(mono), ui->on(CH_MONO));
  gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(speedOn), ui->on(CH_SPEEDON));
  for (int k : {CH_SPEED, CH_MIX, CH_OUT}) {
    gtk_range_set_value(GTK_RANGE(scale[k]), ui->get(k));
    gtk_label_set_text(GTK_LABEL(val[k]), chorusText(k, ui->get(k)).c_str());
  }
  gtk_widget_set_sensitive(scale[CH_SPEED], ui->on(CH_SPEEDON));
  if (gtk_widget_get_visible(levelBox) != (gboolean)ui->on(CH_LEVEL)) {
    gtk_widget_set_visible(levelBox, ui->on(CH_LEVEL));
    gtk_window_resize(GTK_WINDOW(win), 420, 1); // shrink or grow to fit
  }
  gtk_label_set_text(GTK_LABEL(status), ui->status().c_str());
  syncing = false;
}
static GtkWidget *toggle(GtkWidget *w, int param) {
  g_signal_connect(w, "toggled", G_CALLBACK(+[](GtkToggleButton *b, gpointer p) {
    if (syncing) return;
    ui->set(GPOINTER_TO_INT(p), gtk_toggle_button_get_active(b));
    refresh(); }), GINT_TO_POINTER(param));
  return w;
}
static GtkWidget *slider(int i, GtkOrientation o) {
  GtkWidget *s = scale[i] = gtk_scale_new_with_range(o, CHP[i].lo, CHP[i].hi, CHP[i].step);
  gtk_scale_set_draw_value(GTK_SCALE(s), FALSE);
  val[i] = gtk_label_new("");
  gtk_label_set_width_chars(GTK_LABEL(val[i]), 8);
  g_signal_connect(s, "value-changed", G_CALLBACK(+[](GtkRange *r, gpointer p) {
    const int i = GPOINTER_TO_INT(p);
    if (syncing) return;
    ui->set(i, gtk_range_get_value(r));
    gtk_label_set_text(GTK_LABEL(val[i]), chorusText(i, ui->get(i)).c_str()); }), GINT_TO_POINTER(i));
  g_signal_connect(s, "button-press-event", G_CALLBACK(+[](GtkWidget *, GdkEventButton *e, gpointer p) -> gboolean {
    if (e->type != GDK_2BUTTON_PRESS) return FALSE;
    ui->reset(GPOINTER_TO_INT(p)); refresh(); return TRUE; }), GINT_TO_POINTER(i));
  return s;
}
int main(int argc, char **argv) {
  gtk_init(&argc, &argv);
  ChorusTool t; ui = &t;
  win = gemWindow("Gem 60 Chorus DJ-Linux", 420, 200);
  GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8), *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8),
    *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8), *speed = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  pick = gtk_combo_box_text_new();
  g_signal_connect(pick, "changed", G_CALLBACK(+[](GtkComboBox *c, gpointer) {
    auto all = slotsOf(*ui->link.m, P_CHORUS);
    const int n = gtk_combo_box_get_active(c);
    if (!syncing && n >= 0 && n < (int)all.size() && ui->follow(all[n])) refresh(); }), NULL);
  power = toggle(gtk_toggle_button_new_with_label("Power"), CH_ON);
  gtk_box_pack_start(GTK_BOX(top), pick, FALSE, FALSE, 0);
  gtk_box_pack_end(GTK_BOX(top), power, FALSE, FALSE, 0);

  level = toggle(gtk_toggle_button_new_with_label("Level"), CH_LEVEL);
  type[0] = gtk_radio_button_new_with_label(NULL, "I");
  type[1] = gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(type[0]), "II");
  for (GtkWidget *w : type) gtk_toggle_button_set_mode(GTK_TOGGLE_BUTTON(w), FALSE);
  toggle(type[1], CH_TYPE); // toggles both ways as I and II swap
  mono = toggle(gtk_toggle_button_new_with_label("MONO"), CH_MONO);
  gtk_box_pack_start(GTK_BOX(row), level, FALSE, FALSE, 0);
  for (GtkWidget *w : {mono, type[1], type[0]}) gtk_box_pack_end(GTK_BOX(row), w, FALSE, FALSE, 0);

  gtk_box_pack_start(GTK_BOX(speed), gtk_label_new("Speed"), FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(speed), slider(CH_SPEED, GTK_ORIENTATION_HORIZONTAL), TRUE, TRUE, 0);
  speedOn = toggle(gtk_check_button_new_with_label("On"), CH_SPEEDON);
  for (GtkWidget *w : {val[CH_SPEED], speedOn}) gtk_box_pack_start(GTK_BOX(speed), w, FALSE, FALSE, 0);

  levelBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_box_set_homogeneous(GTK_BOX(levelBox), TRUE);
  for (int i : {CH_MIX, CH_OUT}) {
    GtkWidget *col = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4), *s = slider(i, GTK_ORIENTATION_VERTICAL);
    gtk_range_set_inverted(GTK_RANGE(s), TRUE); // up = more
    gtk_widget_set_size_request(s, -1, 150);
    gtk_box_pack_start(GTK_BOX(col), gtk_label_new(i == CH_MIX ? "MIX" : "OUTPUT"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(col), s, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(col), val[i], FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(levelBox), col, TRUE, TRUE, 0);
  }
  status = gtk_label_new("");
  gtk_label_set_line_wrap(GTK_LABEL(status), TRUE);
  for (GtkWidget *w : {top, row, speed, levelBox, status}) gtk_box_pack_start(GTK_BOX(root), w, FALSE, FALSE, 0);
  gtk_container_add(GTK_CONTAINER(win), root);
  g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
  gtk_widget_show_all(win);
  gtk_widget_hide(levelBox);
  refresh();
  g_timeout_add(200, +[](gpointer) -> gboolean { refresh(); return TRUE; }, NULL);
  gtk_main();
}
