#include "../style/qtkit.hpp"
#include "dj.hpp"
#include "route_qt.hpp"

int main(int argc, char **argv) {
  gemEnv();
  QApplication app(argc, argv);
  Dj dj;
  Live &m = *dj.link.m;
  QWidget win; win.setWindowTitle("Gem DJ Linux"); win.setWindowIcon(QIcon::fromTheme("audio-card")); win.resize(420, 300);
  auto *root = new QVBoxLayout(&win);
  auto *power = new QPushButton("OFF"), *rev = new QPushButton("Gem Reverb"), *eq = new QPushButton("Gem EQ"), *cho = new QPushButton("Gem 60 Chorus"), *scan = new QPushButton("Rescan");
  power->setMinimumHeight(64);
  for (auto *b : {power, rev, eq, cho}) b->setCheckable(true);
  auto *dev = new QComboBox;
  auto *status = new QLabel; status->setWordWrap(true);
  auto *row = new QHBoxLayout, *out = new QHBoxLayout;
  row->addWidget(rev); row->addWidget(eq); row->addWidget(cho);
  out->addWidget(new QLabel("Output")); out->addWidget(dev, 1); out->addWidget(scan);
  RouteWindow routeWin(m);
  auto *route = new QPushButton("Route");
  QObject::connect(route, &QPushButton::clicked, [&] { routeWin.show(); routeWin.raise(); });
  root->addWidget(power); root->addLayout(row); root->addWidget(route); root->addLayout(out); root->addWidget(status); root->addStretch();
  auto fill = [&] {
    QSignalBlocker block(dev);
    dev->clear();
    for (auto &d : dj.devs) dev->addItem(QString::fromStdString(d));
    dev->setCurrentIndex(dev->findText(QString::fromStdString(dj.device())));
  };
  auto refresh = [&] {
    dj.tick();
    power->setChecked(m.power); power->setText(m.power ? "ON" : "OFF");
    rev->setChecked(m.reverbOn); eq->setChecked(m.eqOn); cho->setChecked(m.chorusOn);
    status->setText(QString::fromStdString(dj.status()));
  };
  // clicked() is only sent for the person's own clicks, never by setChecked()
  QObject::connect(power, &QPushButton::clicked, [&](bool on) { m.power = on; refresh(); });
  QObject::connect(rev, &QPushButton::clicked, [&](bool on) { m.reverbOn = on; });
  QObject::connect(eq, &QPushButton::clicked, [&](bool on) { m.eqOn = on; });
  QObject::connect(cho, &QPushButton::clicked, [&](bool on) { m.chorusOn = on; });
  QObject::connect(dev, QOverload<int>::of(&QComboBox::currentIndexChanged), [&](int) { dj.select(dev->currentText().toStdString()); });
  QObject::connect(scan, &QPushButton::clicked, [&] { dj.rescan(); fill(); });
  QTimer timer;
  QObject::connect(&timer, &QTimer::timeout, refresh);
  fill(); refresh(); timer.start(200);
  win.show();
  return app.exec();
}
