#include "../style/qtkit.hpp"
#include "tool.hpp"

struct Fader : QSlider { // double-click goes back to the default
  std::function<void()> reset;
  using QSlider::QSlider;
  void mouseDoubleClickEvent(QMouseEvent *) override { reset(); }
};

int main(int argc, char **argv) {
  gemEnv();
  QApplication app(argc, argv);
  ChorusTool ui;
  QWidget win; win.setWindowTitle("Gem 60 Chorus DJ-Linux"); win.setWindowIcon(QIcon::fromTheme("audio-card"));
  auto *root = new QVBoxLayout(&win);
  root->setSizeConstraint(QLayout::SetFixedSize); // shrinks when Level is hidden
  auto *top = new QHBoxLayout, *row = new QHBoxLayout, *speed = new QHBoxLayout;
  auto *pick = new QComboBox;
  auto *power = new QPushButton("Power"), *level = new QPushButton("Level"), *one = new QPushButton("I"),
       *two = new QPushButton("II"), *mono = new QPushButton("MONO");
  for (auto *b : {power, level, one, two, mono}) b->setCheckable(true);
  auto *speedOn = new QCheckBox("On");
  auto *levelBox = new QWidget;
  auto *faders = new QGridLayout(levelBox);
  auto *status = new QLabel; status->setWordWrap(true); status->setMinimumWidth(400);
  Fader *fader[CH_N] = {};
  QLabel *val[CH_N] = {};
  QString picks;
  std::function<void()> refresh;

  auto make = [&](int i, Qt::Orientation o) {
    auto *s = fader[i] = new Fader(o);
    s->setRange(0, std::lround((CHP[i].hi - CHP[i].lo) / CHP[i].step));
    val[i] = new QLabel; val[i]->setMinimumWidth(70);
    QObject::connect(s, &QSlider::valueChanged, [&, i](int pos) { ui.set(i, CHP[i].lo + pos * CHP[i].step); refresh(); });
    s->reset = [&, i] { ui.reset(i); refresh(); };
    return s;
  };
  top->addWidget(pick); top->addStretch(); top->addWidget(power);
  row->addWidget(level); row->addStretch(); row->addWidget(one); row->addWidget(two); row->addWidget(mono);
  speed->addWidget(new QLabel("Speed")); speed->addWidget(make(CH_SPEED, Qt::Horizontal), 1);
  speed->addWidget(val[CH_SPEED]); speed->addWidget(speedOn);
  int col = 0;
  for (int i : {CH_MIX, CH_OUT}) {
    auto *s = make(i, Qt::Vertical);
    s->setMinimumHeight(150);
    faders->addWidget(new QLabel(i == CH_MIX ? "MIX" : "OUTPUT"), 0, col, Qt::AlignHCenter);
    faders->addWidget(s, 1, col, Qt::AlignHCenter);
    faders->addWidget(val[i], 2, col, Qt::AlignHCenter);
    col++;
  }
  root->addLayout(top); root->addLayout(row); root->addLayout(speed); root->addWidget(levelBox); root->addWidget(status);

  refresh = [&] {
    Live &m = *ui.link.m;
    ui.follow(ui.slot);
    QString names;
    for (int s : slotsOf(m, P_CHORUS)) names += QString::fromStdString(nodeName(m, s + 1)) + '\n';
    {
      QSignalBlocker block(pick);
      if (names != picks) {
        picks = names; pick->clear();
        for (int s : slotsOf(m, P_CHORUS)) pick->addItem(QString::fromStdString(nodeName(m, s + 1)), s);
      }
      pick->setCurrentIndex(pick->findData(ui.slot));
    }
    power->setChecked(ui.on(CH_ON)); level->setChecked(ui.on(CH_LEVEL));
    one->setChecked(!ui.on(CH_TYPE)); two->setChecked(ui.on(CH_TYPE));
    mono->setChecked(ui.on(CH_MONO)); speedOn->setChecked(ui.on(CH_SPEEDON));
    for (int k : {CH_SPEED, CH_MIX, CH_OUT}) {
      QSignalBlocker block(fader[k]);
      fader[k]->setValue(std::lround((ui.get(k) - CHP[k].lo) / CHP[k].step));
      val[k]->setText(QString::fromStdString(chorusText(k, ui.get(k))));
    }
    fader[CH_SPEED]->setEnabled(ui.on(CH_SPEEDON));
    levelBox->setVisible(ui.on(CH_LEVEL));
    status->setText(QString::fromStdString(ui.status()));
  };
  // clicked() is only sent for the person's own clicks, never by setChecked()
  auto click = [&](QAbstractButton *b, int param) {
    QObject::connect(b, &QAbstractButton::clicked, [&, param](bool on) { ui.set(param, on); refresh(); });
  };
  click(power, CH_ON); click(level, CH_LEVEL); click(mono, CH_MONO); click(speedOn, CH_SPEEDON);
  QObject::connect(one, &QPushButton::clicked, [&] { ui.set(CH_TYPE, 0); refresh(); });
  QObject::connect(two, &QPushButton::clicked, [&] { ui.set(CH_TYPE, 1); refresh(); });
  QObject::connect(pick, QOverload<int>::of(&QComboBox::currentIndexChanged), [&](int n) {
    if (n >= 0 && ui.follow(pick->itemData(n).toInt())) refresh();
  });
  QTimer timer;
  QObject::connect(&timer, &QTimer::timeout, refresh);
  refresh(); timer.start(200);
  win.show();
  return app.exec();
}
