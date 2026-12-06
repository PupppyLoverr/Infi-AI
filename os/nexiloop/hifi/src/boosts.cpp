#include "boosts.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "base/json.h"
#include "paths.h"

namespace hifi {

using cutefish::base::json::Value;
namespace fs = std::filesystem;

Boosts::Boosts(std::string path)
    : m_path(path.empty() ? dataFile("boosts.json") : std::move(path))
{
    std::ifstream in(m_path);
    std::stringstream ss;
    ss << in.rdbuf();
    const auto v = Value::parse(ss.str());
    if (!v)
        return;
    for (const Value& b : (*v)["boosts"].toArray()) {
        Boost x;
        x.site = b["site"].toString();
        x.enabled = b["enabled"].toBool(true);
        x.css = b["css"].toString();
        x.js = b["js"].toString();
        x.font = b["font"].toString();
        x.dark = b["dark"].toBool(false);
        for (const Value& z : b["zapped"].toArray())
            x.zapped.push_back(z.toString());
        if (!x.site.empty())
            m_items.push_back(x);
    }
}

const Boost* Boosts::find(const std::string& site) const
{
    for (const Boost& b : m_items)
        if (b.site == site)
            return &b;
    return nullptr;
}

void Boosts::set(const Boost& boost)
{
    if (boost.site.empty())
        return;
    for (Boost& b : m_items)
        if (b.site == boost.site) {
            b = boost;
            save();
            return;
        }
    m_items.push_back(boost);
    save();
}

bool Boosts::remove(const std::string& site)
{
    const size_t before = m_items.size();
    m_items.erase(std::remove_if(m_items.begin(), m_items.end(), [&](const Boost& b) { return b.site == site; }),
                  m_items.end());
    if (before == m_items.size())
        return false;
    save();
    return true;
}

bool Boosts::zap(const std::string& site, const std::string& selector)
{
    if (site.empty() || selector.empty())
        return false;
    Boost b;
    if (const Boost* old = find(site))
        b = *old;
    b.site = site;
    if (std::find(b.zapped.begin(), b.zapped.end(), selector) != b.zapped.end())
        return false;
    b.zapped.push_back(selector);
    set(b);
    return true;
}

bool Boosts::unzap(const std::string& site, const std::string& selector)
{
    const Boost* old = find(site);
    if (!old)
        return false;
    Boost b = *old;
    const auto it = std::find(b.zapped.begin(), b.zapped.end(), selector);
    if (it == b.zapped.end())
        return false;
    b.zapped.erase(it);
    set(b);
    return true;
}

void Boosts::save() const
{
    Value list = Value(Value::Array {});
    for (const Boost& b : m_items) {
        Value v = Value::object();
        v.insert("site", b.site);
        v.insert("enabled", b.enabled);
        v.insert("css", b.css);
        v.insert("js", b.js);
        v.insert("font", b.font);
        v.insert("dark", b.dark);
        Value z = Value(Value::Array {});
        for (const std::string& s : b.zapped)
            z.append(s);
        v.insert("zapped", z);
        list.append(v);
    }
    Value root = Value::object();
    root.insert("boosts", list);
    std::error_code ec;
    fs::create_directories(fs::path(m_path).parent_path(), ec);
    std::ofstream(m_path + ".new") << root.serialize(false) << "\n";
    fs::rename(m_path + ".new", m_path, ec);
}

std::string Boosts::script() const
{
    Value list = Value(Value::Array {});
    for (const Boost& b : m_items) {
        if (!b.enabled)
            continue;
        std::string css = b.css;
        for (const std::string& z : b.zapped)
            css += "\n" + z + "{display:none !important}";
        if (!b.font.empty())
            css += "\n*{font-family:\"" + b.font + "\" !important}";
        if (b.dark)
            css += "\nhtml{filter:invert(.9) hue-rotate(180deg) !important;background:#111 !important}"
                   "\nimg,video,picture,canvas,svg image,[style*=\"background-image\"]{filter:invert(1) hue-rotate(180deg) !important}";
        Value v = Value::object();
        v.insert("site", b.site);
        v.insert("css", css);
        v.insert("js", b.js);
        list.append(v);
    }
    if (list.size() == 0)
        return {};
    std::string data = list.serialize(true);
    // Never end the script early from inside a string.
    // "<" only ever sits inside strings in JSON; written as its escape it can never close the script.
    for (size_t at = 0; (at = data.find('<', at)) != std::string::npos; at += 6)
        data.replace(at, 1, "\\u003c");
    return "(function(){const boosts=" + data + R"JS(;
const host=location.hostname;
for (const b of boosts) {
  if (!(host===b.site || host.endsWith('.'+b.site))) continue;
  if (b.css) { const add=()=>{const s=document.createElement('style'); s.dataset.hifiBoost=b.site; s.textContent=b.css;
    (document.head||document.documentElement).appendChild(s);};
    if (document.documentElement) add(); else document.addEventListener('DOMContentLoaded', add); }
  if (b.js) { const run=()=>{ try { (0,eval)(b.js); } catch(e) { console.error('Hi-Fi Boost', e); } };
    if (document.readyState==='loading') document.addEventListener('DOMContentLoaded', run); else run(); }
}})();)JS";
}

std::string mediaScript()
{
    return R"JS((function(){
if (window.top !== window) return;
const post = m => { try { window.webkit.messageHandlers.hifi.postMessage(JSON.stringify(Object.assign({kind:'media'}, m))); } catch(e) {} };
let last = '';
function state(){
  const els = Array.from(document.querySelectorAll('video,audio'));
  const el = els.find(e => !e.paused) || els.find(e => e.currentTime > 0) || els[0];
  const ms = navigator.mediaSession && navigator.mediaSession.metadata;
  const s = {
    playing: !!(el && !el.paused && !el.ended),
    has: !!el,
    video: !!(el && el.tagName === 'VIDEO'),
    title: (ms && ms.title) || document.title,
    artist: (ms && ms.artist) || location.hostname,
    album: (ms && ms.album) || '',
    art: (ms && ms.artwork && ms.artwork.length) ? ms.artwork[ms.artwork.length-1].src : '',
    duration: el && isFinite(el.duration) ? el.duration : 0,
    position: el ? el.currentTime : 0
  };
  const key = JSON.stringify([s.playing, s.has, s.title, s.artist, s.art, Math.round(s.duration)]);
  if (key !== last) { last = key; post(s); }
}
['play','pause','ended','loadedmetadata','emptied'].forEach(t => document.addEventListener(t, state, true));
setInterval(state, 2000);
})();)JS";
}

std::string mediaCommandScript(const std::string& command)
{
    std::string arg;
    std::string cmd = command;
    if (const size_t colon = command.find(':'); colon != std::string::npos) {
        cmd = command.substr(0, colon);
        arg = command.substr(colon + 1);
    }
    double seconds = 0;
    try {
        seconds = arg.empty() ? 0 : std::stod(arg);
    } catch (...) {
    }
    std::ostringstream js;
    js << "(function(){const els=Array.from(document.querySelectorAll('video,audio'));"
          "const el=els.find(e=>!e.paused)||els.find(e=>e.currentTime>0)||els[0];if(!el)return false;";
    if (cmd == "play")
        js << "el.play();";
    else if (cmd == "pause")
        js << "el.pause();";
    else if (cmd == "toggle")
        js << "if(el.paused)el.play();else el.pause();";
    else if (cmd == "seek")
        js << "el.currentTime=" << seconds << ";";
    else if (cmd == "next" || cmd == "previous")
        // Sites set mediaSession handlers; the keyboard's media keys are the next best thing.
        js << "document.dispatchEvent(new KeyboardEvent('keydown',{key:'" << (cmd == "next" ? "MediaTrackNext" : "MediaTrackPrevious")
           << "',bubbles:true}));";
    else if (cmd == "pip")
        js << "const v=el.tagName==='VIDEO'?el:document.querySelector('video');if(!v)return false;"
              "if(document.pictureInPictureElement){document.exitPictureInPicture();}"
              "else if(v.requestPictureInPicture){v.requestPictureInPicture().catch(()=>{});}"
              "else if(v.webkitSetPresentationMode){v.webkitSetPresentationMode(v.webkitPresentationMode==='picture-in-picture'?'inline':'picture-in-picture');}"
              "else return false;";
    js << "return true;})()";
    return js.str();
}

std::string zapPickerScript()
{
    return R"JS((function(){
if (window.__hifiZap) return true; window.__hifiZap = true;
const box = document.createElement('div');
box.style.cssText='position:fixed;pointer-events:none;z-index:2147483647;border:2px solid #e5484d;background:rgba(229,72,77,.15);border-radius:4px;transition:all .05s';
document.documentElement.appendChild(box);
function sel(e){
  if (e.id && /^[A-Za-z][\w-]*$/.test(e.id)) return '#'+e.id;
  const parts=[];
  for (let n=e; n && n.nodeType===1 && n!==document.documentElement && parts.length<5; n=n.parentElement){
    let p=n.tagName.toLowerCase();
    const cls=Array.from(n.classList).filter(c=>/^[A-Za-z][\w-]*$/.test(c)).slice(0,2);
    if (cls.length) p+='.'+cls.join('.');
    const sib=n.parentElement?Array.from(n.parentElement.children).filter(c=>c.tagName===n.tagName):[];
    if (sib.length>1 && !cls.length) p+=':nth-of-type('+(sib.indexOf(n)+1)+')';
    parts.unshift(p);
    if (n.id) break;
  }
  return parts.join(' > ');
}
function move(ev){ const r=ev.target.getBoundingClientRect(); Object.assign(box.style,{left:r.left+'px',top:r.top+'px',width:r.width+'px',height:r.height+'px'}); }
function done(){ document.removeEventListener('mousemove',move,true); document.removeEventListener('click',click,true);
  document.removeEventListener('keydown',key,true); box.remove(); window.__hifiZap=false; }
function click(ev){ ev.preventDefault(); ev.stopPropagation(); const s=sel(ev.target); ev.target.style.display='none';
  try{ window.webkit.messageHandlers.hifi.postMessage(JSON.stringify({kind:'zap', selector:s})); }catch(e){} done(); }
function key(ev){ if(ev.key==='Escape'){ ev.preventDefault(); done(); } }
document.addEventListener('mousemove',move,true); document.addEventListener('click',click,true); document.addEventListener('keydown',key,true);
return true;
})())JS";
}

std::string selectorEscape(const std::string& text)
{
    std::string out;
    for (char c : text) {
        if (c == '"' || c == '\\')
            out += '\\';
        out += c;
    }
    return out;
}

} // namespace hifi
