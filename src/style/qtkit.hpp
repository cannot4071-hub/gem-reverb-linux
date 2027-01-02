// Qt look for every Gem app: native widgets following the GTK theme, no style sheet. See README.txt.
#pragma once
#include <QtWidgets>

// Call before QApplication is created.
inline void gemEnv() { if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORMTHEME")) qputenv("QT_QPA_PLATFORMTHEME", "gtk3"); }
