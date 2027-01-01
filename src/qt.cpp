#include <QtWidgets>
#include "core.hpp"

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
  explicit ScopeView(Scope &sc) : s(sc) { setMinimumHeight(240); }
  void paintEvent(QPaintEvent *) override {
    const char *names[3] = {"DRY", "WET", "MIX"};
    QPainter q(this);
    q.fillRect(rect(), Qt::black);
    int W = width(), H = height() / 3, N = Scope::COLS;
    unsigned pos = s.pos;
    for (int t = 0; t < 3; t++) {
      int top = t * H + 2, h = H - 4, mid = top + h / 2;
      q.setPen(QColor(0, 90, 40));
      for (int k = 0; k <= 4; k++) q.drawLine(0, top + h * k / 4, W, top + h * k / 4);
      for (int c = 0; c < N; c++) if ((pos + c) % 25 == 0) q.drawLine(c * W / N, top, c * W / N, top + h);
      for (int c = 0; c < N; c++) {
        int i = (pos + c) % N;
        double a = mid - s.hi[t][i] * h / 2, b = mid - s.lo[t][i] * h / 2;
        q.fillRect(QRectF(1.0 * c * W / N, a, std::max(1.0, 1.0 * W / N), std::max(1.0, b - a)), QColor(0, 255, 0));
      }
      q.setPen(QColor(0, 255, 0));
      q.drawText(6, top + 12, names[t]);
    }
  }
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
  auto *side = new QCheckBox("Process side signal"), *byp = new QCheckBox("Bypass"), *frz = new QCheckBox("Freeze"), *osc = new QCheckBox("Oscilloscope");
  std::vector<Preset> list;
  auto refill = [&](const QString &sel) {
    list = presets(); pre->clear();
    for (auto &p : list) pre->addItem(QString::fromStdString(p.name));
    pre->setCurrentIndex(pre->findText(sel));
  };
  bar->addWidget(pre); bar->addWidget(name); bar->addWidget(save); bar->addWidget(del); bar->addStretch();
  bar2->addWidget(side); bar2->addWidget(byp); bar2->addWidget(osc); bar2->addWidget(frz); bar2->addStretch();
  bar2->addWidget(new QLabel("Output")); bar2->addWidget(dev);
  root->addLayout(bar); root->addLayout(bar2);
  auto *graph = new Graph(a);
  root->addWidget(graph, 1);
  auto *scope = new ScopeView(a.scope);
  scope->hide();
  root->addWidget(scope, 1);
  QObject::connect(osc, &QCheckBox::toggled, scope, &QWidget::setVisible);
  QTimer frames;
  QObject::connect(&frames, &QTimer::timeout, [scope] { if (scope->isVisible()) scope->update(); });
  frames.start(33);
  auto *grid = new QGridLayout;
  QSlider *sliders[SIDE];
  for (int g = 0; g < 4; g++) {
    auto *box = new QGroupBox(GROUPS[g]);
    auto *t = new QGridLayout(box);
    for (int i = GSTART[g]; i < GSTART[g+1]; i++) {
      auto *s = new QSlider(Qt::Horizontal);
      auto *val = new QLabel(QString::fromStdString(text(i, FACTORY[0].v[i])));
      val->setMinimumWidth(70);
      s->setRange(0, 1000); s->setValue(toPos(i, FACTORY[0].v[i]));
      QObject::connect(s, &QSlider::valueChanged, [&a, graph, val, i](int pos) {
        a.p[i] = toVal(i, pos);
        val->setText(QString::fromStdString(text(i, toVal(i, pos))));
        graph->update();
      });
      t->addWidget(new QLabel(P[i].name), i, 0); t->addWidget(s, i, 1); t->addWidget(val, i, 2);
      sliders[i] = s;
    }
    grid->addWidget(box, g / 2, g % 2);
  }
  root->addLayout(grid);
  auto *status = new QLabel("No output device found");
  root->addWidget(status);
  for (auto &d : outputs()) dev->addItem(QString::fromStdString(d));
  auto start = [&] {
    if (dev->count()) status->setText(QString::fromStdString(a.start(dev->currentText().toStdString())));
  };
  QObject::connect(dev, QOverload<int>::of(&QComboBox::currentIndexChanged), [&](int) { start(); });
  QObject::connect(pre, QOverload<int>::of(&QComboBox::currentIndexChanged), [&](int n) {
    if (n < 0) return;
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
  QObject::connect(frz, &QCheckBox::toggled, [&](bool on) { a.freeze = on; });
  QObject::connect(side, &QCheckBox::toggled, [&](bool on) { a.p[SIDE] = on; graph->update(); });
  QObject::connect(byp, &QCheckBox::toggled, [&](bool on) { a.bypass = on; });
  QTimer timer;
  QObject::connect(&timer, &QTimer::timeout, [&] { if (a.dead) status->setText("Audio stopped: reselect the output"); });
  timer.start(500);
  refill(QString::fromStdString(FACTORY[0].name));
  start();
  win.show();
  if (qEnvironmentVariableIsSet("GEM_SCOPE")) osc->setChecked(true);
  int rc = app.exec();
  a.stop();
  return rc;
}
