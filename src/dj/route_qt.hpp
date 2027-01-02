// The Route window, Qt. Blocks, checks and icons are drawn by the person's Qt style and icon theme.
#pragma once

struct RouteCanvas : QWidget {
  RouteView view;
  explicit RouteCanvas(Live &m) : view(m) { setMinimumSize(640, 320); }
  void mousePressEvent(QMouseEvent *e) override {
    view.press(e->pos().x(), e->pos().y(), e->button() == Qt::RightButton ? 3 : e->button() == Qt::LeftButton ? 1 : 2);
    update();
  }
  void mouseMoveEvent(QMouseEvent *e) override { view.motion(e->pos().x(), e->pos().y()); update(); }
  void mouseReleaseEvent(QMouseEvent *e) override { view.release(e->pos().x(), e->pos().y()); update(); }
  void wheelEvent(QWheelEvent *e) override { view.pan(e->angleDelta().x() / 3.0, e->angleDelta().y() / 3.0); update(); }
  void paintEvent(QPaintEvent *) override {
    QPainter q(this); q.setRenderHint(QPainter::Antialiasing);
    Live &m = view.m;
    const int H = RouteView::H, PAD = RouteView::PAD, MARK = RouteView::MARK, ICON = RouteView::ICON;
    const QColor ink = palette().color(QPalette::WindowText);
    q.fillRect(rect(), palette().brush(QPalette::Base));
    for (int n = 0; n < NODES; n++)
      if (nodeAlive(m, n)) view.fit(n, fontMetrics().horizontalAdvance(QString::fromStdString(nodeName(m, n))));
    view.start(width(), height());
    q.setPen(QPen(ink, 1.5));
    for (int d = 0; d < NODES; d++) for (int s = 0; s < NODES; s++) {
      if (!wired(m, s, d) || !nodeAlive(m, s) || !nodeAlive(m, d)) continue;
      double ax, ay, bx, by; view.port(s, true, ax, ay); view.port(d, false, bx, by);
      q.drawLine(QPointF(ax, ay), QPointF(bx, by));
    }
    if (view.drag == 2) { double ax, ay; view.port(view.node, true, ax, ay); q.drawLine(QPointF(ax, ay), QPointF(view.mx, view.my)); }
    for (int n = 0; n < NODES; n++) {
      if (!nodeAlive(m, n)) continue;
      const bool plugin = RouteView::isPlugin(n);
      const bool on = !plugin || (m.plug[n - 1].on && rackOn(m, m.plug[n - 1].type));
      double x, y; view.origin(n, x, y);
      QStyleOptionButton o;
      o.initFrom(this);
      o.rect = QRect(qRound(x), qRound(y), qRound(view.wide[n]), H);
      o.state = QStyle::State_Raised;
      if (on) o.state |= QStyle::State_Enabled;
      else o.palette.setCurrentColorGroup(QPalette::Disabled);
      style()->drawControl(QStyle::CE_PushButtonBevel, &o, &q, this);
      const int left = o.rect.left() + PAD, mid = o.rect.top() + (H - 16) / 2;
      if (plugin) {
        QStyleOptionButton check = o;
        check.rect = QRect(left + 1, mid, 16, 16);
        check.state = QStyle::State_Enabled | (m.plug[n - 1].on ? QStyle::State_On : QStyle::State_Off);
        style()->drawPrimitive(QStyle::PE_IndicatorCheckBox, &check, &q, this);
        style()->drawItemText(&q, o.rect.adjusted(PAD + MARK, 0, -PAD - MARK, 0), Qt::AlignCenter, o.palette, on,
          QString::fromStdString(nodeName(m, n)), QPalette::ButtonText);
        QIcon::fromTheme("window-close", style()->standardIcon(QStyle::SP_TitleBarCloseButton))
          .paint(&q, o.rect.right() - PAD - 16, mid, 16, 16);
      } else {
        QIcon::fromTheme(n == NODE_IN ? "audio-input-microphone" : "audio-speakers").paint(&q, left, o.rect.top() + (H - ICON) / 2, ICON, ICON);
      }
      q.setPen(Qt::NoPen); q.setBrush(ink);
      for (int out = 0; out < 2; out++) {
        if (out ? n == NODE_OUT : n == NODE_IN) continue;
        double px, py; view.port(n, out, px, py); q.drawEllipse(QPointF(px, py), 5, 5);
      }
      q.setBrush(Qt::NoBrush); q.setPen(QPen(ink, 1.5));
    }
  }
};
struct RouteWindow : QWidget {
  QTimer timer;
  explicit RouteWindow(Live &m) {
    setWindowTitle("Gem DJ Linux - Route"); setWindowIcon(QIcon::fromTheme("audio-card"));
    setAttribute(Qt::WA_QuitOnClose, false);
    resize(860, 500);
    auto *root = new QVBoxLayout(this);
    auto *bar = new QHBoxLayout;
    auto *canvas = new RouteCanvas(m);
    auto button = [&](const char *label, auto action) {
      auto *b = new QPushButton(label);
      QObject::connect(b, &QPushButton::clicked, [canvas, action] { action(canvas->view, canvas->width(), canvas->height()); canvas->update(); });
      bar->addWidget(b);
    };
    button("Add Reverb", [](RouteView &v, int w, int h) { v.add(P_REVERB, w, h); });
    button("Add EQ", [](RouteView &v, int w, int h) { v.add(P_EQ, w, h); });
    button("Add Chorus", [](RouteView &v, int w, int h) { v.add(P_CHORUS, w, h); });
    bar->addStretch();
    button("Go to Input", [](RouteView &v, int w, int h) { v.center(NODE_IN, w, h); });
    button("Go to Output", [](RouteView &v, int w, int h) { v.center(NODE_OUT, w, h); });
    auto *help = new QLabel(ROUTE_HELP); help->setWordWrap(true);
    root->addLayout(bar); root->addWidget(canvas, 1); root->addWidget(help);
    QObject::connect(&timer, &QTimer::timeout, [this, canvas] { if (isVisible()) canvas->update(); });
    timer.start(200);
  }
};
