// GTK look for every Gem app: the person's own GTK theme, nothing painted over it. See README.txt.
#pragma once
#include <gtk/gtk.h>

inline GtkWidget *gemWindow(const char *title, int w, int h) {
  GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(win), title);
  gtk_window_set_icon_name(GTK_WINDOW(win), "audio-card");
  gtk_window_set_default_size(GTK_WINDOW(win), w, h);
  gtk_container_set_border_width(GTK_CONTAINER(win), 10);
  return win;
}
