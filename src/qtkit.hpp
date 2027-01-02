// Qt pieces shared by every Gem app
#pragma once
#include <QtWidgets>
#include "theme.h"

inline void gemTheme(QApplication &app) {
  QPalette p;
  const QColor bg(GEM_BG), panel(GEM_PANEL), text(GEM_TEXT), accent(GEM_ACCENT);
  for (auto r : {QPalette::Window, QPalette::Base}) p.setColor(r, bg);
  for (auto r : {QPalette::Button, QPalette::AlternateBase}) p.setColor(r, panel);
  for (auto r : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText}) p.setColor(r, text);
  p.setColor(QPalette::Highlight, accent); p.setColor(QPalette::HighlightedText, bg);
  app.setPalette(p);
  app.setStyleSheet(
    "QPushButton, QLineEdit, QComboBox { background: #1d212b; color: #e6e9f0; border: 1px solid #2d3342; border-radius: 6px; padding: 4px 10px; }"
    "QPushButton:hover { border-color: #35d6c8; } QPushButton:checked { background: #35d6c8; color: #14161c; }"
    "QPushButton#power { font-size: 28px; font-weight: bold; padding: 22px; border-radius: 14px; }"
    "QGroupBox { border: 1px solid #2d3342; border-radius: 8px; margin-top: 10px; padding-top: 6px; }"
    "QGroupBox::title { subcontrol-origin: margin; left: 10px; }"
    "QSlider::groove:horizontal { height: 5px; background: #2d3342; border-radius: 2px; }"
    "QSlider::sub-page:horizontal { background: #35d6c8; border-radius: 2px; }"
    "QSlider::handle:horizontal { width: 14px; margin: -5px 0; border-radius: 7px; background: #e6e9f0; }");
}
inline void gemEnv() { if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORMTHEME")) qputenv("QT_QPA_PLATFORMTHEME", "gtk3"); }
