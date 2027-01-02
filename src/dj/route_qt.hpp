// The Route window, Qt. Drawn with the theme's text colour (see ../style/README.txt).
#pragma once

struct RouteCanvas : QWidget {
  RouteView view;
  explicit RouteCanvas(Live &m) : view(m) { setMinimumSize(640, 320); }
  void mousePressEvent(QMouseEvent *e) override {
    view.press(e->pos().x(), e->pos().y(), e->button() == Qt::RightButton ? 3 : e->button() == Qt::LeftButton ? 1 : 2, width(), height());
    update();
  }
  void mouseMoveEvent(QMouseEvent *e) override { view.motion(e->pos().x(), e->pos().y(), width(), height()); update(); }
  void mouseReleaseEvent(QMouseEvent *e) override { view.release(e->pos().x(), e->pos().y(), width(), height()); update(); }
  void paintEvent(QPaintEvent *) override {
    QPainter q(this); q.setRenderHint(QPainter::Antialiasing);
    Live &m = view.m;
    const double w = width(), h = height(), W = RouteView::W, H = RouteView::H;
    const QColor ink = palette().color(QPalette::WindowText);
    auto shade = [&](double a) { QColor x = ink; x.setAlphaF(ink.alphaF() * a); return x; };
    q.setPen(QPen(shade(0.7), 1.5));
    for (int d = 0; d < NODES; d++) for (int s = 0; s < NODES; s++) {
      if (!wired(m, s, d) || !nodeAlive(m, s) || !nodeAlive(m, d)) continue;
      double ax, ay, bx, by; view.port(s, true, w, h, ax, ay); view.port(d, false, w, h, bx, by);
      q.drawLine(QPointF(ax, ay), QPointF(bx, by));
    }
    if (view.drag == 2) { double ax, ay; view.port(view.node, true, w, h, ax, ay); q.drawLine(QPointF(ax, ay), QPointF(view.mx, view.my)); }
    for (int n = 0; n < NODES; n++) {
      if (!nodeAlive(m, n)) continue;
      const bool plugin = n != NODE_IN && n != NODE_OUT;
      const bool on = !plugin || (m.plug[n - 1].on && (m.plug[n - 1].type == P_EQ ? m.eqOn : m.reverbOn));
      double x, y, px, py; view.origin(n, w, h, x, y);
      q.fillRect(QRectF(x, y, W, H), shade(on ? 0.12 : 0.03));
      q.setPen(QPen(shade(on ? 0.9 : 0.4), 1.5)); q.setBrush(Qt::NoBrush); q.drawRect(QRectF(x, y, W, H));
      q.drawText(QPointF(x + 28, y + 30), QString::fromStdString(nodeName(m, n)));
      if (plugin) {
        const QRectF box(x + 6, y + 6, 10, 10);
        if (m.plug[n - 1].on) q.fillRect(box, shade(0.9)); else q.drawRect(box);
        q.drawText(QPointF(x + W - 14, y + 15), "x");
      }
      q.setBrush(shade(on ? 0.9 : 0.4));
      for (int out = 0; out < 2; out++) {
        if (out ? n == NODE_OUT : n == NODE_IN) continue;
        view.port(n, out, w, h, px, py); q.drawEllipse(QPointF(px, py), 5, 5);
      }
    }
  }
};
struct RouteWindow : QWidget {
  QTimer timer;
  explicit RouteWindow(Live &m) {
    setWindowTitle("Gem DJ Linux - Route"); setWindowIcon(QIcon::fromTheme("audio-card"));
    setAttribute(Qt::WA_QuitOnClose, false);
    resize(760, 460);
    auto *root = new QVBoxLayout(this);
    auto *bar = new QHBoxLayout;
    auto *canvas = new RouteCanvas(m);
    for (int type : {P_REVERB, P_EQ}) {
      auto *b = new QPushButton(type == P_EQ ? "Add EQ" : "Add Reverb");
      QObject::connect(b, &QPushButton::clicked, [canvas, type] { addPlugin(canvas->view.m, type); canvas->update(); });
      bar->addWidget(b);
    }
    bar->addStretch();
    auto *help = new QLabel(ROUTE_HELP); help->setWordWrap(true);
    root->addLayout(bar); root->addWidget(canvas, 1); root->addWidget(help);
    QObject::connect(&timer, &QTimer::timeout, [this, canvas] { if (isVisible()) canvas->update(); });
    timer.start(200);
  }
};
