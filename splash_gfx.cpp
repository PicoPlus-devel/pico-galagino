// The splash screen of the graphical menu
#include "menu_gfx.h"
#if FRENS_GFX_MENU
#include "splash_picture.h"
#include "repo_code.h"

void splashPage(MenuGfx::Splash &page)
{
    static const MenuGfx::Credit credits[] = {
        {"Galagino", "Till Harbaum"},
        {"GalaginoPlus", "VirtualClaudioBoy"},
        {"12 Konami games", "SolverTwins"},
        {"Z80", "MAME, J. Buchmueller"},
        {nullptr, "Andrei I. Holub"},
        {"Pico port", "@frenskefrens"},
#if HSTX
        {"HDMI driver", "fliperama86"},
#else
        {"DVI driver", "@shuichi_takano"},
#endif
        {"NES/WII controllers", "@PaintYourDragon"},
        {nullptr, "@adafruit"},
    };
    page.picture = &splashPicture;
    page.clip = &splashPictureClip;
    page.title = "Pico-Galagino";
    page.subtitle = "59 arcade classics";
    page.credits = credits;
    page.creditCount = sizeof(credits) / sizeof(credits[0]);
    page.link = "github.com/PicoPlus-devel/pico-galagino";
    page.repo = &repoCode;
}
#endif
