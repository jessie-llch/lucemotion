// SPDX-License-Identifier: GPL-2.0-or-later
#include "effect.h"
namespace KWin
{
KWIN_EFFECT_FACTORY_SUPPORTED(LucemotionEffect, "metadata.json", return LucemotionEffect::supported();)
}
#include "main.moc"
