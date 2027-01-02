#include <QtWidgets>
#include "state.hpp"

struct Graph : QWidget {
  Audio &a;
  explicit Graph(Audio &au) : a(au) { setMinimumHeight(100); }
  void paintEvent(QPaintEvent *) override {
    QPainter q(this);
    float v[NP]; for (int i = 0; i < NP; i++) v[i] = a.p[i];
    float span = std::max(1.f, v[PRE] / 1000 + v[DEC]);
    for (int x = 0; x < width(); x += 4) {
      int h = (int)(height() * shape(v, span * x / width()));
      q.fillRect(x, height() - h, 2, h, palette().windowText());
    }
  }
};

struct ScopeView : QWidget {
  Scope &s;
  ScopeClock clock;
  QElapsedTimer since;
  QTimer frames;
  bool on[3] = {true, true, true};
  explicit ScopeView(Scope &sc) : s(sc) {
    setMinimumSize(320, 180);
    frames.setTimerType(Qt::PreciseTimer);
    QObject::connect(&frames, &QTimer::timeout, [this] {
      if (!isVisible()) return;
      double dt = since.nsecsElapsed() * 1e-9; since.start();
      if (clock.advance(s.pos, dt)) update();
    });
    since.start();
    frames.start(16); // about 60 frames a second
  }
  void paintEvent(QPaintEvent *) override {
    const char *names[3] = {"DRY", "WET", "MIX"};
    QPainter q(this);
    q.fillRect(rect(), Qt::black);
    int shown = on[0] + on[1] + on[2];
    int W = width(), H = height() / std::max(1, shown), N = Scope::COLS;
    unsigned end = clock.end;
    for (int t = 0, slot = 0; t < 3; t++) {
      if (!on[t]) continue;
      int top = slot++ * H + 2, h = H - 4, mid = top + h / 2;
      q.setPen(QColor(0, 90, 40));
      for (int k = 0; k <= 4; k++) q.drawLine(0, top + h * k / 4, W, top + h * k / 4);
      for (int c = 0; c < N; c++) if ((end + c) % 25 == 0) q.drawLine(c * W / N, top, c * W / N, top + h);
      for (int c = 0; c < N; c++) {
        int i = (end - N + c) % Scope::RING;
        double a = mid - s.hi[t][i] * h / 2, b = mid - s.lo[t][i] * h / 2;
        q.fillRect(QRectF(1.0 * c * W / N, a, std::max(1.0, 1.0 * W / N), std::max(1.0, b - a)), QColor(0, 255, 0));
      }
      q.setPen(QColor(0, 255, 0));
      q.drawText(6, top + 12, names[t]);
    }
  }
};

struct Knob : QSlider {
  std::function<void()> reset;
  Knob() : QSlider(Qt::Horizontal) {}
  void mouseDoubleClickEvent(QMouseEvent *e) override { if (e->button() == Qt::LeftButton) reset(); }
};

// The oscilloscope window is only ever hidden, so its size and ticked traces are kept.
struct ScopeWindow : QWidget {
  std::function<void()> closed;
  QCheckBox *boxes[3];
  explicit ScopeWindow(Scope &sc) {
    setWindowTitle("Gem Reverb Linux - Oscilloscope");
    setWindowIcon(QIcon::fromTheme("audio-card"));
    setAttribute(Qt::WA_QuitOnClose, false); // closing the main window still quits
    resize(720, 420);
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0); root->setSpacing(0);
    auto *bar = new QHBoxLayout;
    bar->setContentsMargins(6, 6, 6, 6); bar->setSpacing(16);
    auto *view = new ScopeView(sc);
    const char *names[3] = {"DRY", "WET", "MIX"};
    for (int t = 0; t < 3; t++) {
      auto *box = new QCheckBox(names[t]);
      box->setChecked(true);
      boxes[t] = box;
      QObject::connect(box, &QCheckBox::toggled, [view, t](bool v) { view->on[t] = v; view->update(); });
      bar->addWidget(box);
    }
    bar->addStretch();
    root->addLayout(bar);
    root->addWidget(view, 1);
  }
  void closeEvent(QCloseEvent *e) override { QWidget::closeEvent(e); if (closed) closed(); }
};

int main(int argc, char **argv) {
  if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORMTHEME")) qputenv("QT_QPA_PLATFORMTHEME", "gtk3");
  QApplication app(argc, argv);
  Audio a;
  QWidget win; win.setWindowTitle("Gem Reverb Linux");
  win.setWindowIcon(QIcon::fromTheme("audio-card"));
  win.resize(720, 520);
  auto *root = new QVBoxLayout(&win);
  auto *bar = new QHBoxLayout, *bar2 = new QHBoxLayout;
  auto *pre = new QComboBox, *dev = new QComboBox;
  auto *name = new QLineEdit;
  name->setPlaceholderText("Preset name");
  auto *save = new QPushButton("Save"), *del = new QPushButton("Delete");
  auto *imp = new QPushButton("Import"), *exp = new QPushButton("Export");
  auto *side = new QCheckBox("Process side signal"), *byp = new QCheckBox("Bypass"), *frz = new QCheckBox("Freeze"), *osc = new QCheckBox("Oscilloscope");
  std::vector<Preset> list;
  Preset loaded = FACTORY[0]; // double-click goes back to this
  auto refill = [&](const QString &sel) {
    list = presets(); pre->clear();
    for (auto &p : list) pre->addItem(QString::fromStdString(p.name));
    pre->setCurrentIndex(pre->findText(sel));
  };
  bar->addWidget(pre); bar->addWidget(name); bar->addWidget(save); bar->addWidget(del); bar->addWidget(imp); bar->addWidget(exp); bar->addStretch();
  auto *abBtn = new QPushButton("A/B: A"), *cpy = new QPushButton("Copy to other");
  bar2->addWidget(side); bar2->addWidget(byp); bar2->addWidget(osc); bar2->addWidget(frz); bar2->addWidget(abBtn); bar2->addWidget(cpy); bar2->addStretch();
  bar2->addWidget(new QLabel("Output")); bar2->addWidget(dev);
  root->addLayout(bar); root->addLayout(bar2);
  auto *graph = new Graph(a);
  root->addWidget(graph, 1);
  ScopeWindow scopeWin(a.scope);
  scopeWin.closed = [osc] { osc->setChecked(false); };
  QObject::connect(osc, &QCheckBox::toggled, &scopeWin, &QWidget::setVisible);
  auto *grid = new QGridLayout;
  QSlider *sliders[SIDE];
  for (int g = 0; g < 4; g++) {
    auto *box = new QGroupBox(GROUPS[g]);
    auto *t = new QGridLayout(box);
    for (int i = GSTART[g]; i < GSTART[g+1]; i++) {
      auto *s = new Knob;
      auto *val = new QLabel(QString::fromStdString(text(i, FACTORY[0].v[i])));
      val->setMinimumWidth(70);
      s->setRange(0, 1000); s->setValue(toPos(i, FACTORY[0].v[i]));
      QObject::connect(s, &QSlider::valueChanged, [&a, graph, val, i](int pos) {
        a.p[i] = toVal(i, pos);
        val->setText(QString::fromStdString(text(i, toVal(i, pos))));
        graph->update();
      });
      s->reset = [&a, &loaded, graph, s, val, i] {
        s->setValue(toPos(i, loaded.v[i]));
        a.p[i] = loaded.v[i]; // exact value, not the slider step
        val->setText(QString::fromStdString(text(i, loaded.v[i])));
        graph->update();
      };
      t->addWidget(new QLabel(P[i].name), i, 0); t->addWidget(s, i, 1); t->addWidget(val, i, 2);
      sliders[i] = s;
    }
    grid->addWidget(box, g / 2, g % 2);
  }
  root->addLayout(grid);
  auto *status = new QLabel("No output device found");
  root->addWidget(status);
  for (auto &d : outputs()) dev->addItem(QString::fromStdString(d));
  Settings st = loadState();
  AB ab;
  if (dev->findText(st.device) >= 0) dev->setCurrentIndex(dev->findText(st.device));
  auto setValues = [&](const float *v) {
    for (int i = 0; i < SIDE; i++) {
      sliders[i]->setValue(toPos(i, v[i])); a.p[i] = v[i]; // exact value, not the slider step
    }
    side->setChecked(v[SIDE] > 0.5f); a.p[SIDE] = v[SIDE] > 0.5f;
    graph->update();
  };
  auto live = [&](float *v) { for (int i = 0; i < NP; i++) v[i] = a.p[i]; };
  auto start = [&] {
    if (dev->count()) status->setText(QString::fromStdString(a.start(dev->currentText().toStdString())));
  };
  QObject::connect(dev, QOverload<int>::of(&QComboBox::currentIndexChanged), [&](int) { start(); });
  QObject::connect(pre, QOverload<int>::of(&QComboBox::currentIndexChanged), [&](int n) {
    if (n < 0) return;
    loaded = list[n];
    for (int i = 0; i < SIDE; i++) { sliders[i]->setValue(toPos(i, list[n].v[i])); a.p[i] = list[n].v[i]; }
    side->setChecked(list[n].v[SIDE] > 0.5f);
    name->setText(n < NFACTORY ? QString() : pre->currentText());
    graph->update();
  });
  auto store = [&](bool remove) {
    QString n = name->text();
    float v[NP]; for (int i = 0; i < NP; i++) v[i] = a.p[i];
    bool ok = storePreset(n.toStdString(), remove ? nullptr : v);
    if (ok) refill(remove ? QString() : n);
    status->setText(ok ? (remove ? "Preset deleted" : "Preset saved") : "Enter a name that is not a built-in preset");
  };
  QObject::connect(save, &QPushButton::clicked, [&] { store(false); });
  QObject::connect(del, &QPushButton::clicked, [&] { store(true); });
  QObject::connect(imp, &QPushButton::clicked, [&] {
    QString path = QFileDialog::getOpenFileName(&win, "Import presets", QString(), "JSON (*.json)");
    if (path.isEmpty()) return;
    int n = importPresets(path.toStdString());
    if (n > 0) refill(QString()); // knobs stay as they are
    status->setText(n < 0 ? QString("Not a valid preset file") : QString("Imported presets: %1").arg(n));
  });
  QObject::connect(exp, &QPushButton::clicked, [&] {
    QString path = QFileDialog::getSaveFileName(&win, "Export presets", "presets.json", "JSON (*.json)");
    if (!path.isEmpty()) status->setText(exportPresets(path.toStdString()) ? "Presets exported" : "Export failed: save a preset first and check the folder");
  });
  QObject::connect(frz, &QCheckBox::toggled, [&](bool on) { a.freeze = on; });
  QObject::connect(side, &QCheckBox::toggled, [&](bool on) { a.p[SIDE] = on; graph->update(); });
  QObject::connect(byp, &QCheckBox::toggled, [&](bool on) { a.bypass = on; });
  QObject::connect(abBtn, &QPushButton::clicked, [&] {
    float v[NP]; live(v); ab_flip(&ab, v); setValues(v);
    abBtn->setText(ab.cur ? "A/B: B" : "A/B: A");
  });
  QObject::connect(cpy, &QPushButton::clicked, [&] {
    float v[NP]; live(v); ab_copy(&ab, v);
    status->setText(ab.cur ? "Copied B to A" : "Copied A to B");
  });
  QTimer timer;
  QObject::connect(&timer, &QTimer::timeout, [&] { if (a.dead) status->setText("Audio stopped: reselect the output"); });
  timer.start(500);
  refill(QString::fromUtf8(st.preset));
  setValues(st.v);
  ab_init(&ab, st.v);
  for (int t = 0; t < 3; t++) scopeWin.boxes[t]->setChecked(st.traces[t]);
  scopeWin.resize(st.width, st.height);
  start();
  win.show();
  if (st.scope_open || qEnvironmentVariableIsSet("GEM_SCOPE")) osc->setChecked(true);
  int rc = app.exec();
  live(st.v);
  if (dev->count()) std::snprintf(st.device, sizeof st.device, "%s", dev->currentText().toUtf8().constData());
  std::snprintf(st.preset, sizeof st.preset, "%s", pre->currentText().toUtf8().constData());
  st.scope_open = osc->isChecked();
  for (int t = 0; t < 3; t++) st.traces[t] = scopeWin.boxes[t]->isChecked();
  st.width = scopeWin.width(); st.height = scopeWin.height();
  saveState(st);
  a.stop();
  return rc;
}
