DO NOT CHANGE THE LOOKS OF THE GEM APPS.
=========================================

This applies to everyone: AI agents, people and contributors.

The look is the original Gem Reverb Linux style. It is the project owner's
choice and it stays forever, for every Gem **** Linux app, current and future.

GTK
- Use the person's GTK theme. No CSS, no CSS providers, no custom colours,
  fonts, rounded corners or restyled buttons and sliders.

Qt
- Native widgets with QT_QPA_PLATFORMTHEME=gtk3 (if the person has not set it).
  No style sheets, no custom QPalette, no QStyle.

Custom drawings (graphs)
- Draw with the theme's own text colour on the theme's own background.
- The oscilloscope keeps its colours from ../draw.c.

Terminal (TUI)
- Keep the colours and layout helpers in tuikit.hpp.

New apps must include gtkkit.hpp, qtkit.hpp or tuikit.hpp from this folder.
Fixing bugs and adding features is welcome; restyling is not. Do not
"modernise", "polish" or add a dark/light theme. Only the project owner may
change this rule.
