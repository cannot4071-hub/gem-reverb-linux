// The Route window, GTK. Drawn with the theme's text colour (see ../style/README.txt).
#pragma once

inline gboolean routeDraw(GtkWidget *area, cairo_t *c, gpointer data) {
  RouteView &view = *static_cast<RouteView *>(data);
  Live &m = view.m;
  const double w = gtk_widget_get_allocated_width(area), h = gtk_widget_get_allocated_height(area), W = RouteView::W, H = RouteView::H;
  GdkRGBA ink; GtkStyleContext *style = gtk_widget_get_style_context(area);
  gtk_style_context_get_color(style, gtk_style_context_get_state(style), &ink);
  auto shade = [&](double a) { cairo_set_source_rgba(c, ink.red, ink.green, ink.blue, ink.alpha * a); };
  auto text = [&](double x, double y, const char *s) { cairo_move_to(c, x, y); cairo_show_text(c, s); };
  cairo_set_line_width(c, 1.5); cairo_set_font_size(c, 13);
  shade(0.7);
  for (int d = 0; d < NODES; d++) for (int s = 0; s < NODES; s++) {
    if (!wired(m, s, d) || !nodeAlive(m, s) || !nodeAlive(m, d)) continue;
    double ax, ay, bx, by; view.port(s, true, w, h, ax, ay); view.port(d, false, w, h, bx, by);
    cairo_move_to(c, ax, ay); cairo_line_to(c, bx, by); cairo_stroke(c);
  }
  if (view.drag == 2) { double ax, ay; view.port(view.node, true, w, h, ax, ay); cairo_move_to(c, ax, ay); cairo_line_to(c, view.mx, view.my); cairo_stroke(c); }
  for (int n = 0; n < NODES; n++) {
    if (!nodeAlive(m, n)) continue;
    const bool plugin = n != NODE_IN && n != NODE_OUT;
    const bool on = !plugin || (m.plug[n - 1].on && (m.plug[n - 1].type == P_EQ ? m.eqOn : m.reverbOn));
    double x, y, px, py; view.origin(n, w, h, x, y);
    shade(on ? 0.12 : 0.03); cairo_rectangle(c, x, y, W, H); cairo_fill(c);
    shade(on ? 0.9 : 0.4); cairo_rectangle(c, x, y, W, H); cairo_stroke(c);
    text(x + 28, y + 30, nodeName(m, n).c_str());
    if (plugin) {
      cairo_rectangle(c, x + 6, y + 6, 10, 10);
      if (m.plug[n - 1].on) cairo_fill(c); else cairo_stroke(c);
      text(x + W - 14, y + 15, "x");
    }
    for (int out = 0; out < 2; out++) {
      if (out ? n == NODE_OUT : n == NODE_IN) continue;
      view.port(n, out, w, h, px, py); cairo_arc(c, px, py, 5, 0, 6.2831853); cairo_fill(c);
    }
  }
  return TRUE;
}
inline void openRoute(Live &m) {
  static GtkWidget *win = NULL;
  if (win) { gtk_widget_show(win); gtk_window_present(GTK_WINDOW(win)); return; }
  static RouteView view(m);
  win = gemWindow("Gem DJ Linux - Route", 760, 460);
  GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8), *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8),
    *area = gtk_drawing_area_new(), *help = gtk_label_new(ROUTE_HELP);
  gtk_label_set_line_wrap(GTK_LABEL(help), TRUE);
  for (int type : {P_REVERB, P_EQ}) {
    GtkWidget *b = gtk_button_new_with_label(type == P_EQ ? "Add EQ" : "Add Reverb");
    g_object_set_data(G_OBJECT(b), "type", GINT_TO_POINTER(type));
    g_signal_connect(b, "clicked", G_CALLBACK(+[](GtkButton *b, gpointer) {
      addPlugin(view.m, GPOINTER_TO_INT(g_object_get_data(G_OBJECT(b), "type"))); }), NULL);
    gtk_box_pack_start(GTK_BOX(bar), b, FALSE, FALSE, 0);
  }
  gtk_widget_set_size_request(area, 640, 320);
  gtk_widget_add_events(area, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_BUTTON1_MOTION_MASK);
  g_signal_connect(area, "draw", G_CALLBACK(routeDraw), &view);
  g_signal_connect(area, "button-press-event", G_CALLBACK(+[](GtkWidget *a, GdkEventButton *e, gpointer) -> gboolean {
    if (e->type == GDK_BUTTON_PRESS) view.press(e->x, e->y, e->button, gtk_widget_get_allocated_width(a), gtk_widget_get_allocated_height(a));
    gtk_widget_queue_draw(a); return TRUE; }), NULL);
  g_signal_connect(area, "motion-notify-event", G_CALLBACK(+[](GtkWidget *a, GdkEventMotion *e, gpointer) -> gboolean {
    view.motion(e->x, e->y, gtk_widget_get_allocated_width(a), gtk_widget_get_allocated_height(a));
    gtk_widget_queue_draw(a); return TRUE; }), NULL);
  g_signal_connect(area, "button-release-event", G_CALLBACK(+[](GtkWidget *a, GdkEventButton *e, gpointer) -> gboolean {
    view.release(e->x, e->y, gtk_widget_get_allocated_width(a), gtk_widget_get_allocated_height(a));
    gtk_widget_queue_draw(a); return TRUE; }), NULL);
  gtk_box_pack_start(GTK_BOX(root), bar, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(root), area, TRUE, TRUE, 0);
  gtk_box_pack_start(GTK_BOX(root), help, FALSE, FALSE, 0);
  gtk_container_add(GTK_CONTAINER(win), root);
  g_signal_connect(win, "delete-event", G_CALLBACK(gtk_widget_hide_on_delete), NULL);
  g_timeout_add(200, +[](gpointer a) -> gboolean { if (gtk_widget_get_visible(win)) gtk_widget_queue_draw(GTK_WIDGET(a)); return TRUE; }, area);
  gtk_widget_show_all(win);
}
