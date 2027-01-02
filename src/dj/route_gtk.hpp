// The Route window, GTK. Blocks, checks and icons are drawn by the person's GTK and icon themes.
#pragma once

struct RouteGtk {
  RouteView view;
  GtkWidget *area = nullptr, *button = nullptr, *toggle = nullptr;
  GtkStyleContext *check = nullptr;
  explicit RouteGtk(Live &m) : view(m) {
    button = gtk_button_new(); toggle = gtk_check_button_new();
    g_object_ref_sink(button); g_object_ref_sink(toggle);
    GtkStyleContext *parent = gtk_widget_get_style_context(toggle);
    GtkWidgetPath *path = gtk_widget_path_copy(gtk_style_context_get_path(parent));
    gtk_widget_path_append_type(path, G_TYPE_NONE);
    gtk_widget_path_iter_set_object_name(path, -1, "check");
    check = gtk_style_context_new();
    gtk_style_context_set_path(check, path);
    gtk_style_context_set_parent(check, parent);
    gtk_widget_path_unref(path);
  }
  double width() const { return gtk_widget_get_allocated_width(area); }
  double height() const { return gtk_widget_get_allocated_height(area); }
  void icon(cairo_t *c, GtkStyleContext *style, const char *name, int size, double x, double y) {
    const int scale = gtk_widget_get_scale_factor(area);
    cairo_surface_t *s = gtk_icon_theme_load_surface(gtk_icon_theme_get_default(), name, size, scale,
      gtk_widget_get_window(area), GTK_ICON_LOOKUP_FORCE_SIZE, NULL);
    if (!s) return;
    gtk_render_icon_surface(style, c, s, x, y);
    cairo_surface_destroy(s);
  }
  void draw(cairo_t *c) {
    Live &m = view.m;
    const double H = RouteView::H, PAD = RouteView::PAD, MARK = RouteView::MARK, ICON = RouteView::ICON;
    GtkStyleContext *base = gtk_widget_get_style_context(area), *box = gtk_widget_get_style_context(button);
    gtk_render_background(base, c, 0, 0, width(), height());
    GdkRGBA ink; gtk_style_context_get_color(base, gtk_style_context_get_state(base), &ink);
    PangoLayout *text = gtk_widget_create_pango_layout(area, NULL);
    for (int n = 0; n < NODES; n++) {
      if (!nodeAlive(m, n)) continue;
      int tw = 0, th;
      pango_layout_set_text(text, nodeName(m, n).c_str(), -1);
      pango_layout_get_pixel_size(text, &tw, &th);
      view.fit(n, tw);
    }
    view.start(width(), height());
    gdk_cairo_set_source_rgba(c, &ink);
    cairo_set_line_width(c, 1.5);
    for (int d = 0; d < NODES; d++) for (int s = 0; s < NODES; s++) {
      if (!wired(m, s, d) || !nodeAlive(m, s) || !nodeAlive(m, d)) continue;
      double ax, ay, bx, by; view.port(s, true, ax, ay); view.port(d, false, bx, by);
      cairo_move_to(c, ax, ay); cairo_line_to(c, bx, by); cairo_stroke(c);
    }
    if (view.drag == 2) { double ax, ay; view.port(view.node, true, ax, ay); cairo_move_to(c, ax, ay); cairo_line_to(c, view.mx, view.my); cairo_stroke(c); }
    for (int n = 0; n < NODES; n++) {
      if (!nodeAlive(m, n)) continue;
      const bool plugin = RouteView::isPlugin(n);
      const bool on = !plugin || (m.plug[n - 1].on && rackOn(m, m.plug[n - 1].type));
      double x, y; view.origin(n, x, y);
      gtk_style_context_save(box);
      gtk_style_context_set_state(box, on ? GTK_STATE_FLAG_NORMAL : GTK_STATE_FLAG_INSENSITIVE);
      gtk_render_background(box, c, x, y, view.wide[n], H);
      gtk_render_frame(box, c, x, y, view.wide[n], H);
      if (plugin) {
        int tw, th;
        pango_layout_set_text(text, nodeName(m, n).c_str(), -1);
        pango_layout_get_pixel_size(text, &tw, &th);
        gtk_render_layout(box, c, x + PAD + MARK + RouteView::GAP, y + (H - th) / 2, text);
        gtk_style_context_set_state(check, m.plug[n - 1].on ? GTK_STATE_FLAG_CHECKED : GTK_STATE_FLAG_NORMAL);
        const double cx = x + PAD + 1, cy = y + (H - 16) / 2;
        gtk_render_background(check, c, cx, cy, 16, 16);
        gtk_render_frame(check, c, cx, cy, 16, 16);
        gtk_render_check(check, c, cx, cy, 16, 16);
        icon(c, box, "window-close-symbolic", 16, x + view.wide[n] - PAD - 17, cy);
      } else icon(c, box, n == NODE_IN ? "audio-input-microphone" : "audio-speakers", ICON, x + PAD, y + (H - ICON) / 2);
      gtk_style_context_restore(box);
      gdk_cairo_set_source_rgba(c, &ink);
      for (int out = 0; out < 2; out++) {
        if (out ? n == NODE_OUT : n == NODE_IN) continue;
        double px, py; view.port(n, out, px, py);
        cairo_new_sub_path(c); cairo_arc(c, px, py, 5, 0, 6.2831853); cairo_fill(c);
      }
    }
    g_object_unref(text);
  }
};

inline void openRoute(Live &m) {
  static GtkWidget *win = NULL;
  if (win) { gtk_widget_show(win); gtk_window_present(GTK_WINDOW(win)); return; }
  static RouteGtk ui(m);
  win = gemWindow("Gem DJ Linux - Route", 860, 500);
  GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8), *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8),
    *help = gtk_label_new(ROUTE_HELP);
  ui.area = gtk_drawing_area_new();
  gtk_style_context_add_class(gtk_widget_get_style_context(ui.area), GTK_STYLE_CLASS_VIEW);
  gtk_label_set_line_wrap(GTK_LABEL(help), TRUE);
  auto button = [&](const char *label, int id, bool end) {
    GtkWidget *b = gtk_button_new_with_label(label);
    g_signal_connect(b, "clicked", G_CALLBACK(+[](GtkButton *, gpointer p) {
      const int id = GPOINTER_TO_INT(p);
      if (id < 2 || id == 4) ui.view.add(id == 4 ? P_CHORUS : id ? P_EQ : P_REVERB, ui.width(), ui.height());
      else ui.view.center(id == 2 ? NODE_IN : NODE_OUT, ui.width(), ui.height());
      gtk_widget_queue_draw(ui.area); }), GINT_TO_POINTER(id));
    (end ? gtk_box_pack_end : gtk_box_pack_start)(GTK_BOX(bar), b, FALSE, FALSE, 0);
  };
  button("Add Reverb", 0, false); button("Add EQ", 1, false); button("Add Chorus", 4, false);
  button("Go to Output", 3, true); button("Go to Input", 2, true);
  gtk_widget_set_size_request(ui.area, 640, 320);
  gtk_widget_add_events(ui.area, GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_BUTTON_MOTION_MASK | GDK_SCROLL_MASK);
  g_signal_connect(ui.area, "draw", G_CALLBACK(+[](GtkWidget *, cairo_t *c, gpointer) -> gboolean { ui.draw(c); return TRUE; }), NULL);
  g_signal_connect(ui.area, "button-press-event", G_CALLBACK(+[](GtkWidget *a, GdkEventButton *e, gpointer) -> gboolean {
    if (e->type == GDK_BUTTON_PRESS) ui.view.press(e->x, e->y, e->button);
    gtk_widget_queue_draw(a); return TRUE; }), NULL);
  g_signal_connect(ui.area, "motion-notify-event", G_CALLBACK(+[](GtkWidget *a, GdkEventMotion *e, gpointer) -> gboolean {
    ui.view.motion(e->x, e->y); gtk_widget_queue_draw(a); return TRUE; }), NULL);
  g_signal_connect(ui.area, "button-release-event", G_CALLBACK(+[](GtkWidget *a, GdkEventButton *e, gpointer) -> gboolean {
    ui.view.release(e->x, e->y); gtk_widget_queue_draw(a); return TRUE; }), NULL);
  g_signal_connect(ui.area, "scroll-event", G_CALLBACK(+[](GtkWidget *a, GdkEventScroll *e, gpointer) -> gboolean {
    const double step = 40;
    if (e->direction == GDK_SCROLL_UP) ui.view.pan(0, step);
    else if (e->direction == GDK_SCROLL_DOWN) ui.view.pan(0, -step);
    else if (e->direction == GDK_SCROLL_LEFT) ui.view.pan(step, 0);
    else if (e->direction == GDK_SCROLL_RIGHT) ui.view.pan(-step, 0);
    gtk_widget_queue_draw(a); return TRUE; }), NULL);
  gtk_box_pack_start(GTK_BOX(root), bar, FALSE, FALSE, 0);
  gtk_box_pack_start(GTK_BOX(root), ui.area, TRUE, TRUE, 0);
  gtk_box_pack_start(GTK_BOX(root), help, FALSE, FALSE, 0);
  gtk_container_add(GTK_CONTAINER(win), root);
  g_signal_connect(win, "delete-event", G_CALLBACK(gtk_widget_hide_on_delete), NULL);
  g_timeout_add(200, +[](gpointer) -> gboolean { if (gtk_widget_get_visible(win)) gtk_widget_queue_draw(ui.area); return TRUE; }, NULL);
  gtk_widget_show_all(win);
}
