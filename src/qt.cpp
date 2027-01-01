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

int main(int argc, char **argv) {
  if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORMTHEME")) qputenv("QT_QPA_PLATFORMTHEME", "gtk3");
  QApplication app(argc, argv);
  Audio a;
  QWidget win; win.setWindowTitle("Gem Reverb Linux");
  win.setWindowIcon(QIcon::fromTheme("audio-card"));
  win.resize(720, 520);
  auto *root = new QVBoxLayout(&win);
  auto *bar = new QHBoxLayout;
  auto *pre = new QComboBox, *dev = new QComboBox;
  auto *side = new QCheckBox("Process side signal"), *byp = new QCheckBox("Bypass");
  for (auto n : PRESET_NAMES) pre->addItem(n);
  bar->addWidget(pre); bar->addWidget(side); bar->addWidget(byp); bar->addStretch();
  bar->addWidget(new QLabel("Output")); bar->addWidget(dev);
  root->addLayout(bar);
  auto *graph = new Graph(a);
  root->addWidget(graph, 1);
  auto *grid = new QGridLayout;
  QSlider *sliders[SIDE];
  for (int g = 0; g < 4; g++) {
    auto *box = new QGroupBox(GROUPS[g]);
    auto *t = new QGridLayout(box);
    for (int i = GSTART[g]; i < GSTART[g+1]; i++) {
      auto *s = new QSlider(Qt::Horizontal);
      auto *val = new QLabel(QString::fromStdString(text(i, PRESETS[0][i])));
      val->setMinimumWidth(70);
      s->setRange(0, 1000); s->setValue(toPos(i, PRESETS[0][i]));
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
    for (int i = 0; i < SIDE; i++) { sliders[i]->setValue(toPos(i, PRESETS[n][i])); a.p[i] = PRESETS[n][i]; }
    graph->update();
  });
  QObject::connect(side, &QCheckBox::toggled, [&](bool on) { a.p[SIDE] = on; graph->update(); });
  QObject::connect(byp, &QCheckBox::toggled, [&](bool on) { a.bypass = on; });
  QTimer timer;
  QObject::connect(&timer, &QTimer::timeout, [&] { if (a.dead) status->setText("Audio stopped: reselect the output"); });
  timer.start(500);
  start();
  win.show();
  int rc = app.exec();
  a.stop();
  return rc;
}
