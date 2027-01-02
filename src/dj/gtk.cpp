#include "../style/gtkkit.hpp"
#include "dj.hpp"
#include "route_gtk.hpp"

static Dj *dj;
static GtkWidget *power, *rev, *eqb, *cho, *dev, *status;
static bool syncing = false;

static gboolean refresh(gpointer) {
  dj->tick();
  syncing = true;
  Live &m = *dj->link.m;
  gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(power), m.power);
  gtk_button_set_label(GTK_BUTTON(power), m.power ? "ON" : "OFF");
  gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(rev), m.reverbOn);
  gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(eqb), m.eqOn);
  gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(cho), m.chorusOn);
  gtk_label_set_text(GTK_LABEL(status), dj->status().c_str());
  syncing = false;
  return TRUE;
}
static void fill() {
  syncing = true;
  gtk_combo_box_text_remove_all(GTK_COMBO_BOX_TEXT(dev));
  for (size_t i = 0; i < dj->devs.size(); i++) {
    gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(dev), dj->devs[i].c_str());
    if (dj->devs[i] == dj->device()) gtk_combo_box_set_active(GTK_COMBO_BOX(dev), i);
  }
  syncing = false;
}
static void toggled(GtkToggleButton *b, gpointer which) {
  if (syncing) return;
  static_cast<std::atomic<bool> *>(which)->store(gtk_toggle_button_get_active(b));
  refresh(NULL);
}
int main(int argc, char **argv) {
  gtk_init(&argc, &argv);
  Dj d; dj = &d;
  GtkWidget *win = gemWindow("Gem DJ Linux", 420, 300), *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12),
    *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  power = gtk_toggle_button_new_with_label("OFF");
  gtk_widget_set_size_request(power, -1, 64);
  rev = gtk_toggle_button_new_with_label("Gem Reverb");
  eqb = gtk_toggle_button_new_with_label("Gem EQ");
  cho = gtk_toggle_button_new_with_label("Gem 60 Chorus");
  dev = gtk_combo_box_text_new();
  GtkWidget *scan = gtk_button_new_with_label("Rescan");
  status = gtk_label_new("");
  gtk_label_set_line_wrap(GTK_LABEL(status), TRUE);
  gtk_box_set_homogeneous(GTK_BOX(row), TRUE);
  for (GtkWidget *w : {rev, eqb, cho}) gtk_box_pack_start(GTK_BOX(row), w, TRUE, TRUE, 0);
  GtkWidget *out = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  gtk_box_pack_start(GTK_BOX(out), gtk_label_new("Output"), FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(out), dev, TRUE, TRUE, 0);
  gtk_box_pack_start(GTK_BOX(out), scan, FALSE, FALSE, 0);
  GtkWidget *route = gtk_button_new_with_label("Route");
  g_signal_connect(route, "clicked", G_CALLBACK(+[](GtkButton *, gpointer) { openRoute(*dj->link.m); }), NULL);
  for (GtkWidget *w : {power, row, route, out, status}) gtk_box_pack_start(GTK_BOX(root), w, FALSE, FALSE, 0);
  gtk_container_add(GTK_CONTAINER(win), root);
  Live &m = *d.link.m;
  g_signal_connect(power, "toggled", G_CALLBACK(toggled), &m.power);
  g_signal_connect(rev, "toggled", G_CALLBACK(toggled), &m.reverbOn);
  g_signal_connect(eqb, "toggled", G_CALLBACK(toggled), &m.eqOn);
  g_signal_connect(cho, "toggled", G_CALLBACK(toggled), &m.chorusOn);
  g_signal_connect(dev, "changed", G_CALLBACK(+[](GtkComboBoxText *c, gpointer) {
    gchar *s = gtk_combo_box_text_get_active_text(c);
    if (s && !syncing) dj->select(s);
    g_free(s); }), NULL);
  g_signal_connect(scan, "clicked", G_CALLBACK(+[](GtkButton *, gpointer) { dj->rescan(); fill(); }), NULL);
  g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), NULL);
  fill(); refresh(NULL);
  g_timeout_add(200, refresh, NULL);
  gtk_widget_show_all(win);
  gtk_main();
}
