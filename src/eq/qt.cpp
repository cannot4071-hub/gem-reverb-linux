#include "../style/qtkit.hpp"
#include "editor.hpp"

struct Bands : QWidget {
  static constexpr int TOP = 20, BOTTOM = 18;
  EqUi &ui; bool held = false;
  explicit Bands(EqUi &u) : ui(u) { setMinimumSize(620, 220); }
  int band(double x) const { return std::max(0, std::min(EQ_BANDS - 1, (int)(x / width() * EQ_BANDS))); }
  float level(double y) const { return (1 - 2 * (y - TOP) / (height() - TOP - BOTTOM)) * ui.range(); }
  void mousePressEvent(QMouseEvent *e) override {
    int b = band(e->pos().x());
    if (e->pos().y() < TOP) ui.cycle(b);
    else if (e->button() == Qt::RightButton) ui.resetBand(b);
    else if (e->button() == Qt::LeftButton) { held = true; ui.press(b, level(e->pos().y())); }
    update();
  }
  void mouseMoveEvent(QMouseEvent *e) override { if (held) { ui.drag(band(e->pos().x()), level(e->pos().y())); update(); } }
  void mouseReleaseEvent(QMouseEvent *) override { held = false; }
  void paintEvent(QPaintEvent *) override {
    QPainter q(this); q.setRenderHint(QPainter::Antialiasing);
    double W = width(), bw = W / EQ_BANDS, h = height() - TOP - BOTTOM, mid = TOP + h / 2, r = ui.range();
    const QColor ink = palette().color(QPalette::WindowText);
    auto shade = [&](double a) { QColor x = ink; x.setAlphaF(ink.alphaF() * a); return x; };
    for (int i = -2; i <= 2; i++) q.setPen(shade(i ? 0.15 : 0.4)), q.drawLine(QPointF(0, mid + i * h / 4), QPointF(W, mid + i * h / 4));
    QFont f = font(); f.setPixelSize(10); q.setFont(f);
    for (int b = 0; b < EQ_BANDS; b++) {
      double y = mid - ui.value(b) / r * h / 2, x = b * bw;
      int s = ui.stateOf(b);
      q.fillRect(QRectF(x + 2, std::min(y, mid), bw - 4, std::fabs(y - mid)), shade(s == EQ_OFF ? 0.05 : 0.2));
      q.fillRect(QRectF(x + 2, y - 2, bw - 4, 4), shade(s == EQ_ON ? 0.8 : 0.3));
      // band box: filled = on, crossed = locked, empty = off
      QRectF box(x + bw / 2 - 5, 5, 10, 10);
      q.setPen(shade(0.8));
      if (s == EQ_ON) q.fillRect(box, shade(0.8)); else q.drawRect(box);
      if (s == EQ_LOCKED) { q.drawLine(box.topLeft(), box.bottomRight()); q.drawLine(box.topRight(), box.bottomLeft()); }
      if (b % 3 == 2) { q.setPen(shade(0.7)); q.drawText(QPointF(x, height() - 5), QString::fromStdString(eqHz(b))); }
    }
    EqTarget t = ui.target(); // the heard curve
    QPolygonF line;
    for (int b = 0; b < EQ_BANDS; b++) {
      double v = ui.pan ? (t.db[0][b] - t.db[1][b]) / -24 : std::max(t.db[0][b], t.db[1][b]) / EQ_RANGE;
      line << QPointF((b + 0.5) * bw, mid - std::max(-1.0, std::min(1.0, v)) * h / 2);
    }
    q.setPen(QPen(ink, 1.5)); q.drawPolyline(line);
  }
};
struct Knob : QSlider {
  std::function<void()> reset;
  Knob() : QSlider(Qt::Horizontal) {}
  void mouseDoubleClickEvent(QMouseEvent *e) override { if (e->button() == Qt::LeftButton) reset(); }
};

int main(int argc, char **argv) {
  gemEnv();
  QApplication app(argc, argv);
  EqUi ui;
  QWidget win; win.setWindowTitle("Gem EQ Linux"); win.setWindowIcon(QIcon::fromTheme("audio-card")); win.resize(860, 600);
  auto *root = new QVBoxLayout(&win);
  auto *bar = new QHBoxLayout, *bar2 = new QHBoxLayout, *bar3 = new QHBoxLayout;
  auto *pre = new QComboBox; auto *name = new QLineEdit; name->setPlaceholderText("Preset name");
  auto *status = new QLabel; auto *area = new Bands(ui);
  QSlider *knobs[EQ_KNOBS]; QLabel *vals[EQ_KNOBS];
  auto *byp = new QCheckBox("Bypass");
  auto *pick = new QComboBox;
  auto refresh = [&] {
    ui.follow(ui.slot);
    Live &m = *ui.link.m;
    QStringList names, shown;
    int sel = -1;
    for (int s : slotsOf(m, P_EQ)) { if (s == ui.slot) sel = names.size(); names << QString::fromStdString(nodeName(m, s + 1)); }
    for (int i = 0; i < pick->count(); i++) shown << pick->itemText(i);
    {
      QSignalBlocker block(pick);
      if (shown != names) { pick->clear(); pick->addItems(names); }
      pick->setCurrentIndex(sel);
    }
    byp->setChecked(ui.plug().eqBypass);
    for (int i = 0; i < EQ_KNOBS; i++) {
      float v = ui.plug().eq[i];
      QSignalBlocker block(knobs[i]);
      knobs[i]->setValue(std::lround((v - EQK[i].lo) / EQK[i].step));
      vals[i]->setText(QString::fromStdString(eqText(i, v)));
    }
    status->setText(QString::fromStdString(ui.status()));
    area->update();
  };
  auto refill = [&] {
    QSignalBlocker block(pre);
    pre->clear();
    for (auto &p : ui.list) pre->addItem(QString::fromStdString(p.name));
    pre->setCurrentIndex(ui.find(ui.preset));
  };
  auto button = [&](QBoxLayout *box, const char *label, std::function<void()> act) {
    auto *b = new QPushButton(label); box->addWidget(b);
    QObject::connect(b, &QPushButton::clicked, [act, &refill, &refresh] { act(); refill(); refresh(); });
    return b;
  };
  bar2->addWidget(pick);
  QObject::connect(pick, QOverload<int>::of(&QComboBox::currentIndexChanged), [&](int n) {
    auto all = slotsOf(*ui.link.m, P_EQ);
    if (n >= 0 && n < (int)all.size() && ui.follow(all[n])) { refill(); refresh(); }
  });
  bar->addWidget(pre); bar->addWidget(name);
  button(bar, "Save", [&] { ui.save(name->text().toStdString()); });
  button(bar, "Delete", [&] { ui.remove(name->text().toStdString()); });
  button(bar, "Import", [&] { QString p = QFileDialog::getOpenFileName(&win, "Import presets", QString(), "JSON (*.json)"); if (!p.isEmpty()) ui.import(p.toStdString()); });
  button(bar, "Export", [&] { QString p = QFileDialog::getSaveFileName(&win, "Export presets", "eq-presets.json", "JSON (*.json)"); if (!p.isEmpty()) ui.export_(p.toStdString()); });
  button(bar, "A/B", [&] { ui.flip(); });
  button(bar, "Copy to other", [&] { ui.copy(); });
  bar->addWidget(byp); bar->addStretch();
  QObject::connect(byp, &QCheckBox::toggled, [&](bool on) { ui.plug().eqBypass = on; });
  auto *group = new QButtonGroup(&win);
  for (int k = 0; k < EQ_BANKS; k++) {
    auto *b = new QPushButton(BANKS[k]); b->setCheckable(true); b->setChecked(k == 1); group->addButton(b); bar2->addWidget(b);
    QObject::connect(b, &QPushButton::clicked, [&, k] { ui.selectBank(k); refresh(); });
  }
  auto *panb = new QPushButton("PAN"); panb->setCheckable(true); bar2->addWidget(panb); bar2->addStretch();
  QObject::connect(panb, &QPushButton::clicked, [&](bool on) { ui.pan = on; refresh(); });
  auto *mode = new QComboBox; for (auto n : DRAWS) mode->addItem(n); bar3->addWidget(mode);
  QObject::connect(mode, QOverload<int>::of(&QComboBox::currentIndexChanged), [&](int i) { ui.mode = i; });
  button(bar3, "Flat", [&] { ui.flat(); });
  button(bar3, "Random", [&] { ui.random(); });
  button(bar3, "Interpolate 1-8", [&] { ui.interpolate(); });
  auto *an = new QPushButton("Analyze (hold)"); bar3->addWidget(an); bar3->addStretch();
  QObject::connect(an, &QPushButton::pressed, [&] { ui.analyze(true); refresh(); });
  QObject::connect(an, &QPushButton::released, [&] { ui.analyze(false); refresh(); });
  auto *grid = new QGridLayout;
  for (int i = 0; i < EQ_KNOBS; i++) {
    auto *s = new Knob; knobs[i] = s; vals[i] = new QLabel; vals[i]->setMinimumWidth(80);
    s->setRange(0, std::lround((EQK[i].hi - EQK[i].lo) / EQK[i].step));
    int x = i % 2 * 3, y = i / 2;
    grid->addWidget(new QLabel(EQK[i].name), y, x); grid->addWidget(s, y, x + 1); grid->addWidget(vals[i], y, x + 2);
    QObject::connect(s, &QSlider::valueChanged, [&, i](int pos) { ui.knob(i, EQK[i].lo + pos * EQK[i].step); refresh(); });
    s->reset = [&, i] { ui.resetKnob(i); refresh(); };
  }
  root->addLayout(bar); root->addLayout(bar2); root->addLayout(bar3);
  root->addWidget(area, 1); root->addLayout(grid); root->addWidget(status);
  QObject::connect(pre, QOverload<int>::of(&QComboBox::currentIndexChanged), [&](int n) {
    if (n < 0) return;
    ui.load(n); name->setText(n < EQ_NFACTORY ? QString() : pre->currentText()); refresh();
  });
  QTimer timer;
  QObject::connect(&timer, &QTimer::timeout, [&] { if (!area->held) refresh(); });
  refill(); refresh(); timer.start(200);
  win.show();
  return app.exec();
}
