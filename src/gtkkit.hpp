// GTK pieces shared by every Gem app
#pragma once
#include <gtk/gtk.h>
#include "theme.h"

inline void gemColor(cairo_t *c, unsigned rgb, double a = 1) {
  cairo_set_source_rgba(c, (rgb >> 16 & 255) / 255.0, (rgb >> 8 & 255) / 255.0, (rgb & 255) / 255.0, a);
}
inline void gemTheme() {
  static const char *css =
    "window, dialog { background: #14161c; color: #e6e9f0; }"
    "label, checkbutton, radiobutton { color: #e6e9f0; }"
    "frame > border { border: 1px solid #2d3342; border-radius: 8px; }"
    "button, entry, combobox button { background: #1d212b; color: #e6e9f0; border: 1px solid #2d3342; border-radius: 6px; box-shadow: none; text-shadow: none; }"
    "button:hover { border-color: #35d6c8; }"
    "button:checked { background: #35d6c8; color: #14161c; }"
    "button:checked label { color: #14161c; }"
    "button.power { font-size: 28px; font-weight: bold; padding: 22px; border-radius: 14px; }"
    "scale trough { background: #2d3342; } scale highlight { background: #35d6c8; } scale slider { background: #e6e9f0; }";
  GtkCssProvider *p = gtk_css_provider_new();
  gtk_css_provider_load_from_data(p, css, -1, NULL);
  gtk_style_context_add_provider_for_screen(gdk_screen_get_default(), GTK_STYLE_PROVIDER(p), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  g_object_unref(p);
}
inline GtkWidget *gemWindow(const char *title, int w, int h) {
  GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
  gtk_window_set_title(GTK_WINDOW(win), title);
  gtk_window_set_icon_name(GTK_WINDOW(win), "audio-card");
  gtk_window_set_default_size(GTK_WINDOW(win), w, h);
  gtk_container_set_border_width(GTK_CONTAINER(win), 10);
  return win;
}
