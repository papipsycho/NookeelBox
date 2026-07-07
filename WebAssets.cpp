#include "WebAssets.h"

#include <Arduino.h>

namespace WebAssets
{
const char LogoSvg[] PROGMEM =
    "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 64 64' role='img' aria-label='NookeelBox'>"
    "<rect width='64' height='64' rx='14' fill='#f0eee8'/>"
    "<rect x='13' y='21' width='30' height='22' rx='5' fill='#252525'/>"
    "<circle cx='28' cy='32' r='7' fill='#18794e'/>"
    "<circle cx='28' cy='32' r='3' fill='#f0eee8'/>"
    "<path d='M48 24v16' stroke='#18794e' stroke-width='3.5' stroke-linecap='round'/>"
    "<path d='M54 28v8' stroke='#18794e' stroke-width='3.5' stroke-linecap='round'/>"
    "<path d='M60 30v4' stroke='#18794e' stroke-width='3.5' stroke-linecap='round'/>"
    "</svg>";

const char NavStyles[] PROGMEM =
    "nav{display:flex;justify-content:space-between;align-items:center;margin-bottom:12px}"
    ".brand{display:flex;align-items:center;gap:10px;text-decoration:none;color:inherit}"
    ".brand span{font-size:1.35rem;font-weight:600}"
    "nav .settings{color:#333;text-decoration:none}";

const char NavBrand[] PROGMEM =
    "<a class='brand' href='/'><img src='/logo.png' width='40' height='40' alt='NookeelBox logo'>"
    "<span>NookeelBox</span></a>";

const char NavSettingsLink[] PROGMEM = "<a class='settings' href='/settings'>Settings</a>";
} // namespace WebAssets
