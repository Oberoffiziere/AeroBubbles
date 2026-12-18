#include "aerobubbles.h"

namespace KWin
{

KWIN_EFFECT_FACTORY_SUPPORTED(
    AeroBubblesEffect,
    "aerobubbles.json",
    return AeroBubblesEffect::supported();)

} // namespace KWin

// Q_OBJECT inside KWIN_EFFECT_FACTORY_SUPPORTED is invisible to the compiler.
// The moc output (plugin metadata + qt_plugin_instance) must be compiled into
// this translation unit; otherwise the .so is not a Qt plugin.
#include "main.moc"
