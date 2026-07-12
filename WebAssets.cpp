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
    "nav{display:flex;justify-content:space-between;align-items:center;margin-bottom:12px;gap:12px}"
    ".brand{display:flex;align-items:center;gap:10px;text-decoration:none;color:inherit}"
    ".brand span{font-size:1.35rem;font-weight:600}"
    ".nav-end{display:flex;align-items:center;gap:14px;flex-shrink:0}"
    ".battery{font-weight:600;font-size:.95rem;color:#18794e;background:#e8f5ef;padding:6px 12px;border-radius:999px;white-space:nowrap}"
    ".battery.low{color:#b42318;background:#fdecec}"
    ".battery.charging{color:#0f5c3a;background:#dff5ea}"
    "nav .settings{color:#333;text-decoration:none}";

const char NavBrand[] PROGMEM =
    "<a class='brand' href='/'><img src='/logo.png' width='40' height='40' alt='NookeelBox logo'>"
    "<span>NookeelBox</span></a>";

const char NavEndOpen[] PROGMEM = "<div class='nav-end'>";

const char NavBatteryBadge[] PROGMEM =
    "<span id='battery-badge' class='battery' aria-label='Battery level'>--%</span>";

const char NavSettingsLink[] PROGMEM = "<a class='settings' href='/settings'>Settings</a>";

const char NavEndClose[] PROGMEM = "</div>";

const char BatteryRefreshScript[] PROGMEM =
    "<script>(function(){function u(b,d){if(!b||!d)return;"
    "b.classList.remove('low','charging');"
    "if(d.charging)b.classList.add('charging');"
    "else if(d.percent<20)b.classList.add('low');}"
    "function refreshBattery(){fetch('/api/battery').then(function(r){return r.json();})"
    ".then(function(d){var b=document.getElementById('battery-badge');"
    "if(b){if(d.ok){b.textContent=d.percent+'%';u(b,d);}else{b.textContent='--%';}}"
    "var s=document.getElementById('battery-status');"
    "if(s&&d.ok)s.textContent=d.label;}).catch(function(){});}"
    "refreshBattery();setInterval(refreshBattery,5000);})();</script>";
} // namespace WebAssets
