#include "pages.h"

#include <map>
#include <vector>

namespace hifi {

using cutefish::base::json::Value;

std::string tintColor(const std::string& tint)
{
    static const std::map<std::string, std::string> colors = {
            {"violet", "#7c5cff"}, {"blue", "#3b82f6"},  {"teal", "#14b8a6"},  {"green", "#22c55e"},
            {"amber", "#f59e0b"},  {"rose", "#f43f5e"},  {"red", "#ef4444"},   {"orange", "#f97316"},
            {"pink", "#ec4899"},   {"cyan", "#06b6d4"},  {"graphite", "#6b7280"}, {"grey", "#9ca3af"},
            {"yellow", "#eab308"}, {"purple", "#a855f7"}};
    if (auto it = colors.find(tint); it != colors.end())
        return it->second;
    if (tint.size() == 7 && tint[0] == '#')
        return tint;
    return "#7c5cff";
}

PageLook pageLook(const std::string& theme, bool systemDark, const std::string& accent, const std::string& density,
                  const std::string& font, int fontSize)
{
    PageLook l;
    l.dark = theme == "dark" || (theme != "light" && systemDark);
    l.accent = tintColor(accent);
    l.density = density;
    l.font = font;
    l.fontSize = fontSize;
    return l;
}

std::string pageName(const std::string& url)
{
    if (url.rfind("hifi://", 0) != 0)
        return {};
    std::string rest = url.substr(7);
    const size_t end = rest.find_first_of("/?#");
    return end == std::string::npos ? rest : rest.substr(0, end);
}

std::string pageArgument(const std::string& url)
{
    const std::string name = pageName(url);
    if (name.empty())
        return {};
    std::string rest = url.substr(7 + name.size());
    if (!rest.empty() && (rest[0] == '/' || rest[0] == '?'))
        rest.erase(0, 1);
    if (const size_t hash = rest.find('#'); hash != std::string::npos)
        rest.resize(hash);
    return rest;
}

std::string queryValue(const std::string& query, const std::string& key)
{
    size_t at = 0;
    while (at <= query.size()) {
        const size_t amp = query.find('&', at);
        const std::string part = query.substr(at, amp == std::string::npos ? std::string::npos : amp - at);
        const size_t eq = part.find('=');
        if (part.substr(0, eq) == key) {
            std::string v = eq == std::string::npos ? std::string() : part.substr(eq + 1);
            std::string out;
            for (size_t i = 0; i < v.size(); ++i) {
                if (v[i] == '%' && i + 2 < v.size()) {
                    try {
                        out += char(std::stoi(v.substr(i + 1, 2), nullptr, 16));
                        i += 2;
                        continue;
                    } catch (...) {
                    }
                }
                out += v[i] == '+' ? ' ' : v[i];
            }
            return out;
        }
        if (amp == std::string::npos)
            break;
        at = amp + 1;
    }
    return {};
}

const std::vector<std::pair<std::string, std::string>>& pageList()
{
    static const std::vector<std::pair<std::string, std::string>> list = {
            {"hifi://newtab", "New tab"},        {"hifi://settings", "Settings"},
            {"hifi://history", "History"},       {"hifi://bookmarks", "Bookmarks"},
            {"hifi://downloads", "Downloads"},   {"hifi://archive", "Archive"},
            {"hifi://agents", "Agent spaces"},   {"hifi://automations", "Automations"},
            {"hifi://memory", "Memory"},         {"hifi://projects", "Projects"},
            {"hifi://undo", "Undo bin"},         {"hifi://import", "Import from another browser"},
            {"hifi://boosts", "Boosts"},         {"hifi://shortcuts", "Keyboard shortcuts"},
    };
    return list;
}

namespace {

std::string css(const PageLook& l)
{
    const std::string bg = l.dark ? "#16161a" : "#f7f7f9";
    const std::string card = l.dark ? "#202026" : "#ffffff";
    const std::string text = l.dark ? "#ececf1" : "#1c1c22";
    const std::string sub = l.dark ? "#9a9aa6" : "#6b6b78";
    const std::string line = l.dark ? "#2e2e36" : "#e6e6ec";
    const std::string fam = l.font == "serif"   ? "'Source Serif 4', 'Noto Serif', Georgia, serif"
                            : l.font == "mono"  ? "'JetBrains Mono', 'Fira Code', 'DejaVu Sans Mono', monospace"
                            : l.font == "rounded" ? "'Nunito', 'Quicksand', 'Inter', sans-serif"
                                                  : "'Inter', 'Cantarell', 'Noto Sans', system-ui, sans-serif";
    const std::string pad = l.density == "compact" ? "6px" : l.density == "roomy" ? "14px" : "10px";
    return ":root{--bg:" + bg + ";--card:" + card + ";--text:" + text + ";--sub:" + sub + ";--line:" + line +
           ";--accent:" + l.accent + ";--pad:" + pad + ";--fs:" + std::to_string(l.fontSize) + "px;color-scheme:" +
           (l.dark ? "dark" : "light") + "}" + R"CSS(
*{box-sizing:border-box}
html,body{margin:0;background:var(--bg);color:var(--text);font:var(--fs)/1.45 )CSS" + fam + R"CSS(}
main{max-width:880px;margin:0 auto;padding:32px 24px 64px}
h1{font-size:1.9em;margin:.2em 0 .1em;font-weight:700;letter-spacing:-.01em}
h2{font-size:1.15em;margin:1.6em 0 .5em;font-weight:650}
h3{font-size:1em;margin:1.2em 0 .4em}
.sub{color:var(--sub)}
a{color:var(--accent);text-decoration:none}a:hover{text-decoration:underline}
.top{display:flex;align-items:center;gap:12px;flex-wrap:wrap;margin-bottom:18px}
.top .grow{flex:1}
.card{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:calc(var(--pad) + 4px) calc(var(--pad) + 8px);margin:10px 0}
.list{background:var(--card);border:1px solid var(--line);border-radius:14px;overflow:hidden}
.row{display:flex;align-items:center;gap:12px;padding:var(--pad) 14px;border-top:1px solid var(--line);min-height:44px}
.row:first-child{border-top:0}
.row:hover{background:color-mix(in srgb,var(--accent) 6%,transparent)}
.row .main{flex:1;min-width:0}
.row .title{white-space:nowrap;overflow:hidden;text-overflow:ellipsis;font-weight:550}
.row .detail{white-space:nowrap;overflow:hidden;text-overflow:ellipsis;color:var(--sub);font-size:.88em}
.badge{width:28px;height:28px;border-radius:8px;display:grid;place-items:center;font-weight:700;color:#fff;flex:none;font-size:.85em}
button,.btn{font:inherit;border:1px solid var(--line);background:var(--card);color:var(--text);border-radius:9px;padding:6px 12px;cursor:pointer}
button:hover{border-color:var(--accent)}
button.primary{background:var(--accent);border-color:var(--accent);color:#fff}
button.danger{color:#e5484d}
button.link{border:0;background:none;color:var(--accent);padding:4px 6px}
input,textarea,select{font:inherit;color:var(--text);background:var(--bg);border:1px solid var(--line);border-radius:9px;padding:7px 10px;outline:none}
input:focus,textarea:focus,select:focus{border-color:var(--accent);box-shadow:0 0 0 3px color-mix(in srgb,var(--accent) 25%,transparent)}
textarea{width:100%;min-height:90px;resize:vertical;font-family:'JetBrains Mono','DejaVu Sans Mono',monospace;font-size:.9em}
.empty{color:var(--sub);text-align:center;padding:40px 0}
.pill{display:inline-block;padding:1px 8px;border-radius:99px;font-size:.8em;background:color-mix(in srgb,var(--accent) 14%,transparent);color:var(--accent)}
.pill.ok{background:#22c55e22;color:#16a34a}.pill.bad{background:#ef444422;color:#e5484d}.pill.warn{background:#f59e0b22;color:#d97706}
.day{color:var(--sub);font-size:.85em;margin:18px 4px 6px;text-transform:uppercase;letter-spacing:.06em}
.switch{position:relative;width:38px;height:22px;flex:none}
.switch input{opacity:0;width:0;height:0}
.switch span{position:absolute;inset:0;background:var(--line);border-radius:22px;transition:.15s;cursor:pointer}
.switch span:before{content:"";position:absolute;width:18px;height:18px;left:2px;top:2px;background:#fff;border-radius:50%;transition:.15s;box-shadow:0 1px 2px #0003}
.switch input:checked+span{background:var(--accent)}
.switch input:checked+span:before{transform:translateX(16px)}
.answer{line-height:1.6}
.answer table{border-collapse:collapse;margin:10px 0;width:100%}
.answer th,.answer td{border:1px solid var(--line);padding:6px 10px;text-align:left}
.answer pre{background:var(--bg);border:1px solid var(--line);border-radius:10px;padding:10px;overflow:auto}
.answer code{background:color-mix(in srgb,var(--text) 8%,transparent);padding:1px 5px;border-radius:5px;font-size:.9em}
.answer pre code{background:none;padding:0}
.answer a.cite{display:inline-grid;place-items:center;min-width:18px;height:18px;border-radius:9px;background:color-mix(in srgb,var(--accent) 18%,transparent);font-size:.75em;margin:0 1px;vertical-align:super}
.answer blockquote{border-left:3px solid var(--accent);margin:8px 0;padding:2px 12px;color:var(--sub)}
.msg{margin:18px 0}.msg.user{font-weight:600;font-size:1.15em}
.sources{display:flex;flex-wrap:wrap;gap:8px;margin-top:8px}
.source{border:1px solid var(--line);border-radius:10px;padding:6px 10px;max-width:260px;font-size:.85em;background:var(--card)}
.source b{display:block;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
nav.tabs{display:flex;gap:6px;flex-wrap:wrap;margin:8px 0 14px}
nav.tabs a{padding:6px 12px;border-radius:99px;border:1px solid var(--line);color:var(--text)}
nav.tabs a.on{background:var(--accent);border-color:var(--accent);color:#fff;text-decoration:none}
.grid{display:grid;grid-template-columns:repeat(auto-fill,minmax(120px,1fr));gap:12px}
.tile{background:var(--card);border:1px solid var(--line);border-radius:14px;padding:14px 10px;text-align:center;cursor:pointer;color:var(--text)}
.tile:hover{border-color:var(--accent);text-decoration:none}
.tile .badge{margin:0 auto 8px;width:38px;height:38px;border-radius:11px;font-size:1.05em}
.tile div{white-space:nowrap;overflow:hidden;text-overflow:ellipsis;font-size:.9em}
kbd{font:inherit;font-size:.85em;border:1px solid var(--line);border-bottom-width:2px;border-radius:6px;padding:1px 6px;background:var(--card)}
.hero{min-height:70vh;display:flex;flex-direction:column;justify-content:center}
.ask{display:flex;gap:8px;background:var(--card);border:1px solid var(--line);border-radius:18px;padding:8px 8px 8px 16px;box-shadow:0 8px 30px #0000000f}
.ask input{flex:1;border:0;background:none;font-size:1.25em;padding:8px 0;box-shadow:none}
.ask input:focus{box-shadow:none}
.chips{display:flex;gap:8px;flex-wrap:wrap;margin-top:12px}
.chip{border:1px solid var(--line);border-radius:99px;padding:5px 12px;cursor:pointer;background:var(--card);font-size:.9em}
.chip:hover{border-color:var(--accent)}
.field{display:flex;align-items:center;gap:14px;padding:var(--pad) 14px;border-top:1px solid var(--line);min-height:48px}
.field:first-child{border-top:0}
.field label{flex:1}
.field input[type=text]{width:320px;max-width:50%}
.field input[type=number]{width:90px}
@media (max-width:600px){main{padding:20px 14px}.field input[type=text]{width:100%;max-width:none}.field{flex-wrap:wrap}}
)CSS";
}

const char* kCommon = R"JS(
const post=(action,extra)=>{try{window.webkit.messageHandlers.hifi.postMessage(JSON.stringify(Object.assign({page:PAGE,action:action},extra||{})));}catch(e){console.log('hifi',action,e);}};
function h(tag,attrs,...kids){const e=document.createElement(tag);
 for(const [k,v] of Object.entries(attrs||{})){ if(k.startsWith('on')&&typeof v==='function')e.addEventListener(k.slice(2),v);
  else if(k==='html')e.innerHTML=v; else if(k==='value')e.value=v; else if(k==='checked')e.checked=!!v;
  else if(v===true)e.setAttribute(k,''); else if(v!==false&&v!=null)e.setAttribute(k,v);}
 for(const k of kids.flat(9)){ if(k==null||k===false)continue; e.append(k.nodeType?k:document.createTextNode(String(k))); } return e;}
const app=document.getElementById('app');
function host(u){try{return new URL(u).hostname.replace(/^www\./,'')}catch(e){return u||''}}
const TINTS=['#7c5cff','#3b82f6','#14b8a6','#22c55e','#f59e0b','#f43f5e','#ec4899','#06b6d4'];
function badge(u,t){const n=host(u)||t||'?';let s=0;for(const c of n)s=(s*31+c.charCodeAt(0))>>>0;
 return h('div',{class:'badge',style:'background:'+TINTS[s%TINTS.length]},(n.replace(/^hifi:\/\//,'')[0]||'?').toUpperCase());}
function when(t){ if(!t) return ''; const ms=t>1e12?t:t*1000; const d=(Date.now()-ms)/1000;
 if(d<60) return 'just now'; if(d<3600) return Math.floor(d/60)+' min ago'; if(d<86400) return Math.floor(d/3600)+' h ago';
 const dt=new Date(ms); return dt.toLocaleDateString(undefined,{day:'numeric',month:'short',year:(Date.now()-ms>3e10?'numeric':undefined)})+' '+dt.toLocaleTimeString(undefined,{hour:'2-digit',minute:'2-digit'});}
function dayOf(t){const ms=t>1e12?t:t*1000;const d=new Date(ms);const today=new Date();const y=new Date(Date.now()-864e5);
 if(d.toDateString()===today.toDateString())return 'Today'; if(d.toDateString()===y.toDateString())return 'Yesterday';
 return d.toLocaleDateString(undefined,{weekday:'long',day:'numeric',month:'long'});}
function size(b){ if(!b) return '0 bytes'; if(b<1e3) return b+' bytes'; if(b<1e6) return (b/1e3).toFixed(0)+' KB'; if(b<1e9) return (b/1e6).toFixed(1)+' MB'; return (b/1e9).toFixed(2)+' GB'; }
function top(title,sub,...actions){return h('div',{class:'top'},h('div',{class:'grow'},h('h1',{},title),sub?h('div',{class:'sub'},sub):null),...actions);}
function empty(t){return h('div',{class:'empty'},t);}
function filter(ph,fn){const i=h('input',{type:'search',placeholder:ph,style:'width:240px',oninput:()=>fn(i.value.toLowerCase())});return i;}
function toggle(on,fn){const i=h('input',{type:'checkbox',checked:on,onchange:()=>fn(i.checked)});return h('label',{class:'switch'},i,h('span'));}
function confirmDo(msg,fn){ if(window.confirm(msg)) fn(); }
)JS";

// ---- the pages --------------------------------------------------------------------------------

const char* kNewTab = R"JS(
document.title = D.private ? 'Private tab' : 'New tab';
const hr=new Date().getHours();
const greet = D.private ? 'Private window' : (hr<5?'Good night':hr<12?'Good morning':hr<18?'Good afternoon':'Good evening');
const input=h('input',{placeholder: D.ai ? 'Search, ask anything, or type an address' : 'Search or type an address', autofocus:true});
const go=()=>{const t=input.value.trim(); if(t) post('go',{text:t});};
const ask=()=>{const t=input.value.trim(); if(t) post('ask',{text:t});};
input.addEventListener('keydown',e=>{ if(e.key==='Enter'){ e.preventDefault(); (e.ctrlKey||e.metaKey)&&D.ai?ask():go(); }});
const buttons=[h('button',{class:'primary',onclick:go},'Go')];
if(D.ai){ buttons.unshift(h('button',{onclick:ask,title:'Ctrl+Enter'},'Ask'));
  if(D.dictation) buttons.unshift(h('button',{class:'link',title:'Dictate',onclick:()=>post('dictate')},'🎙'));}
const box=h('div',{class:'ask'},input,...buttons);
const chips=h('div',{class:'chips'});
if(D.ai && !D.private) for(const s of ['Summarise my open tabs','Plan a weekend trip','Compare two laptops']) chips.append(h('span',{class:'chip',onclick:()=>{input.value=s; ask();}},s));
const tiles=h('div',{class:'grid'});
for(const t of (D.top||[])) tiles.append(h('a',{class:'tile',href:t.url},badge(t.url,t.title),h('div',{},t.title||host(t.url))));
app.append(h('div',{class:'hero'},
  h('h1',{style:'font-size:2.4em;margin-bottom:6px'},greet),
  h('div',{class:'sub',style:'margin-bottom:22px'}, D.private ? 'Nothing from this window is kept, and no agent can see or use it.' : (D.space?('Space: '+D.space):'')),
  box, chips,
  (D.top||[]).length ? h('h2',{},'Frequent') : null, tiles,
  (D.recent||[]).length ? h('h2',{},'Recently closed') : null,
  (D.recent||[]).length ? h('div',{class:'list'},(D.recent||[]).map(r=>h('div',{class:'row',onclick:()=>post('reopen',{id:r.id})},badge(r.url,r.title),h('div',{class:'main'},h('div',{class:'title'},r.title||r.url),h('div',{class:'detail'},host(r.url)))))) : null));
setTimeout(()=>input.focus(),30);
)JS";

const char* kSettings = R"JS(
document.title='Settings';
const sections=['General','Tabs','Privacy','Appearance','AI','Safeguards','Agents','Advanced'];
const cur=sections.includes(D.section)?D.section:'General';
const nav=h('nav',{class:'tabs'},sections.map(s=>h('a',{href:'hifi://settings/'+s.toLowerCase(),class:s===cur?'on':''},s)));
const list=h('div',{class:'list'});
for(const it of D.items.filter(i=>i.section===cur)){
  let control;
  const set=v=>post('set',{key:it.key,value:String(v)});
  if(it.choices==='on|off') control=toggle(it.value==='on',v=>set(v?'on':'off'));
  else if(it.choices.startsWith('#')){ const [lo,hi]=it.choices.slice(1).split('-').map(Number);
    control=h('input',{type:'number',min:lo,max:hi,value:it.value,onchange:e=>set(e.target.value)}); }
  else if(it.choices){ control=h('select',{onchange:e=>set(e.target.value)},it.choices.split('|').map(c=>{const o=h('option',{value:c},c); if(c===it.value)o.selected=true; return o;})); }
  else control=h('input',{type:'text',value:it.value,placeholder:it.fallback||'',onchange:e=>set(e.target.value)});
  list.append(h('div',{class:'field'},h('label',{},it.label,it.key==='ai'?h('div',{class:'sub'},'Off hides every AI feature: Ask, the agent sidebar, Tidy by topic, expeditions, automations, memory and dictation.'):null),control));
}
app.append(top('Settings','Hi-Fi '+(D.version||'')),nav,list);
if(cur==='General'){
  app.append(h('h2',{},'Import'),h('div',{class:'card'},'Bring bookmarks, history and spaces over from Chrome, Firefox, Zen or Arc. ',h('a',{href:'hifi://import'},'Import…')));
  app.append(h('h2',{},'Shortcuts'),h('div',{class:'card'},'Every key of the current preset: ',h('a',{href:'hifi://shortcuts'},'Keyboard shortcuts')));
}
if(cur==='Privacy'){
  app.append(h('h2',{},'Your own block rules'),h('div',{class:'card'},
    h('div',{class:'sub'},'Rules in '+D.blocklist+' (one per line: ||host^, site##selector, @@||host^). They apply to pages loaded after you save.'),
    (()=>{const t=h('textarea',{value:D.userRules||''}); return [t,h('div',{style:'margin-top:8px'},h('button',{class:'primary',onclick:()=>post('save-rules',{text:t.value})},'Save rules'))];})()),
    h('h2',{},'Clear data'),h('div',{class:'card'},
      h('button',{onclick:()=>confirmDo('Clear all history?',()=>post('clear-history'))},'Clear history'),' ',
      h('button',{onclick:()=>confirmDo('Sign out of every site and clear stored site data?',()=>post('clear-site-data'))},'Clear cookies and site data'),' ',
      h('button',{onclick:()=>post('clear-cache')},'Clear cache')));
}
if(cur==='AI'){
  app.append(h('h2',{},'Where answers come from'),h('div',{class:'card'}, D.nl?['nL Intelligence is running and answers questions, keeps memories and takes dictation. ',h('a',{href:'hifi://memory'},'Memory')]:['nL Intelligence is not running; answers come from the agent program above (',D.agentName||'none found',').']));
  const mcp=h('div',{class:'list'});
  (D.mcp||[]).forEach((m,i)=>mcp.append(h('div',{class:'row'},h('div',{class:'main'},h('div',{class:'title'},m.name),h('div',{class:'detail'},m.url||[m.command].concat(m.args||[]).join(' '))),
     toggle(m.enabled,v=>post('mcp-enable',{name:m.name,on:v})),h('button',{class:'link danger',onclick:()=>post('mcp-remove',{name:m.name})},'Remove'))));
  if(!(D.mcp||[]).length) mcp.append(h('div',{class:'row sub'},'No MCP servers yet.'));
  const n=h('input',{placeholder:'Name'}),c=h('input',{placeholder:'Command and arguments, or https:// address',style:'flex:1'});
  app.append(h('h2',{},'MCP servers'),h('div',{class:'sub',style:'margin-bottom:8px'},'Tools the agent can use. Written to '+D.mcpPath+' and handed to agent programs that read MCP settings.'),mcp,
    h('div',{class:'top',style:'margin-top:10px'},n,c,h('button',{class:'primary',onclick:()=>{ if(n.value&&c.value) post('mcp-add',{name:n.value,command:c.value}); }},'Add')));
  const sk=h('div',{class:'list'});
  (D.skills||[]).forEach(s=>sk.append(h('div',{class:'row'},h('div',{class:'main'},h('div',{class:'title'},s.name,s.builtIn?h('span',{class:'pill',style:'margin-left:8px'},'built in'):null),h('div',{class:'detail'},s.description||s.path)),h('button',{class:'link',onclick:()=>post('open-file',{path:s.path})},'Open'))));
  if(!(D.skills||[]).length) sk.append(h('div',{class:'row sub'},'No skills yet. Put a folder with a SKILL.md in '+D.skillsDir+'.'));
  app.append(h('h2',{},'Skills'),sk,h('div',{style:'margin-top:8px'},h('button',{onclick:()=>post('open-file',{path:D.skillsDir})},'Open skills folder')));
}
if(cur==='Agents'){
  app.append(h('h2',{},'Driving Hi-Fi from an agent'),h('div',{class:'card'},
    h('p',{},'Agents get spaces of their own and drive them with ',h('code',{},'hi-fi agent'),' (or D-Bus ',h('code',{},'org.nexiloop.HiFi'),'). Your own spaces and private windows refuse every command.'),
    h('p',{},'The skill that teaches an agent the commands: ',h('a',{href:'#',onclick:e=>{e.preventDefault();post('open-file',{path:D.skill});}},D.skill)),
    h('p',{},h('a',{href:'hifi://agents'},'Agent spaces and their logs →'))));
}
if(cur==='Advanced'){
  app.append(h('div',{class:'card'},
   h('p',{},'Settings file: ',h('code',{},D.path)),
   h('p',{},'Data: ',h('code',{},D.dataDir)),
   h('p',{},'Memory now: ',h('b',{},D.memoryNow||'?'),' for ',String(D.liveTabs||0),' live tabs and ',String(D.sleepingTabs||0),' sleeping.'),
   h('button',{onclick:()=>post('sleep-all')},'Put background tabs to sleep now'),' ',
   h('button',{onclick:()=>post('open-file',{path:D.path})},'Open settings file')));
}
)JS";

const char* kHistory = R"JS(
document.title='History';
const listBox=h('div');
function draw(q){ listBox.innerHTML=''; let day='', list=null, n=0;
  for(const v of D.items){ if(q && !(v.title||'').toLowerCase().includes(q) && !v.url.toLowerCase().includes(q)) continue;
    const d=dayOf(v.time); if(d!==day){ day=d; listBox.append(h('div',{class:'day'},d)); list=h('div',{class:'list'}); listBox.append(list); }
    n++; list.append(h('div',{class:'row'},badge(v.url,v.title),h('a',{class:'main',href:v.url},h('div',{class:'title'},v.title||v.url),h('div',{class:'detail'},host(v.url)+' · '+when(v.time))),
      h('button',{class:'link',onclick:()=>post('remove',{url:v.url})},'Forget')));
  }
  if(!n) listBox.append(empty(q?'Nothing matches.':'No history yet.')); }
app.append(top('History',D.items.length+' pages',filter('Search history',draw),h('button',{class:'danger',onclick:()=>confirmDo('Clear all history?',()=>post('clear'))},'Clear')),listBox);
draw('');
)JS";

const char* kBookmarks = R"JS(
document.title='Bookmarks';
const listBox=h('div',{class:'list'});
function draw(q){ listBox.innerHTML=''; let n=0;
  for(const b of D.items){ if(q && !(b.title||'').toLowerCase().includes(q) && !b.url.toLowerCase().includes(q)) continue; n++;
    listBox.append(h('div',{class:'row'},badge(b.url,b.title),h('a',{class:'main',href:b.url},h('div',{class:'title'},b.title||b.url),h('div',{class:'detail'},host(b.url))),
      h('button',{class:'link',onclick:()=>post('pin',{url:b.url,title:b.title})},'Pin'),
      h('button',{class:'link danger',onclick:()=>post('remove',{url:b.url})},'Remove'))); }
  if(!n) listBox.append(h('div',{class:'row'},empty(q?'Nothing matches.':'No bookmarks. Bookmark a page with Ctrl+Shift+D.'))); }
app.append(top('Bookmarks',D.items.length+' saved',filter('Search bookmarks',draw)),listBox); draw('');
)JS";

const char* kDownloads = R"JS(
document.title='Downloads';
const listBox=h('div',{class:'list'});
for(const d of D.items){
  const state=d.state==='running'?h('span',{class:'pill'},d.total?Math.round(100*d.bytes/d.total)+'%':size(d.bytes)):d.state==='done'?h('span',{class:'pill ok'},size(d.bytes)):h('span',{class:'pill bad'},'failed');
  listBox.append(h('div',{class:'row'},h('div',{class:'badge',style:'background:var(--accent)'},'↓'),
    h('div',{class:'main'},h('div',{class:'title'},d.name),h('div',{class:'detail'},host(d.url)+' · '+when(d.id))),state,
    d.state==='done'?h('button',{class:'link',onclick:()=>post('open',{path:d.path})},'Open'):null,
    h('button',{class:'link',onclick:()=>post('show',{path:d.path})},'Show in folder')));
}
if(!D.items.length) listBox.append(h('div',{class:'row'},empty('Nothing downloaded yet.')));
app.append(top('Downloads',D.dir?('Saved in '+D.dir):'',h('button',{onclick:()=>post('clear')},'Clear finished')),listBox);
)JS";

const char* kArchive = R"JS(
document.title='Archive';
const listBox=h('div',{class:'list'});
function draw(q){ listBox.innerHTML=''; let n=0;
 for(const t of D.items){ if(q && !(t.title||'').toLowerCase().includes(q) && !(t.url||'').toLowerCase().includes(q)) continue; n++;
  listBox.append(h('div',{class:'row'},badge(t.url,t.title),h('div',{class:'main'},h('div',{class:'title'},t.title||t.url),h('div',{class:'detail'},host(t.url)+' · archived '+when(t.archivedAt)+(t.space?' · '+t.space:''))),
   h('button',{class:'link',onclick:()=>post('restore',{id:t.id})},'Restore'),
   h('button',{class:'link danger',onclick:()=>post('delete',{id:t.id})},'Delete'))); }
 if(!n) listBox.append(h('div',{class:'row'},empty(q?'Nothing matches.':'Nothing archived. Tabs you have not opened for '+D.hours+' hours come here and stay '+D.days+' days.'))); }
app.append(top('Archive',D.items.length+' tabs',filter('Search the archive',draw),h('button',{onclick:()=>post('archive-now')},'Archive idle tabs now')),listBox); draw('');
)JS";

const char* kAgents = R"JS(
document.title='Agent spaces';
const stateClass={running:'',paused:'warn',user:'warn',done:'ok',failed:'bad',idle:''};
app.append(top('Agent spaces','Agents work in spaces of their own. Your spaces and private windows are off limits to them.',
  h('button',{class:'primary',onclick:()=>{const n=prompt('Name of the new agent space','Agent'); if(n) post('new',{name:n});}},'New agent space')));
if(!D.spaces.length) app.append(h('div',{class:'card'},empty('No agent spaces yet. An agent makes one with: hi-fi agent new --name "Research"')));
for(const s of D.spaces){
  const log=h('div',{class:'list',style:'margin-top:10px;max-height:320px;overflow:auto'});
  for(const a of (s.audit||[]).slice().reverse()) log.append(h('div',{class:'row'},h('div',{class:'main'},h('div',{class:'title'},a.cmd+' '+(a.detail||'')),h('div',{class:'detail'},when(a.time)+' · '+a.outcome))));
  if(!(s.audit||[]).length) log.append(h('div',{class:'row sub'},'Nothing done yet.'));
  const acts=[];
  if(s.state==='user') acts.push(h('button',{class:'primary',onclick:()=>post('handback',{id:s.id})},'Hand back'));
  else if(s.state==='running'||s.state==='paused') acts.push(h('button',{onclick:()=>post('takeover',{id:s.id})},'Take over'));
  if(s.state==='running'||s.state==='paused') acts.push(h('button',{class:'danger',onclick:()=>post('stop',{id:s.id})},'Stop'));
  acts.push(h('button',{onclick:()=>post('show',{id:s.id})},'Show'));
  acts.push(h('button',{class:'link danger',onclick:()=>confirmDo('Close this agent space and its tabs?',()=>post('close',{id:s.id}))},'Close'));
  app.append(h('div',{class:'card'},
    h('div',{class:'top',style:'margin:0'},h('div',{class:'grow'},h('h2',{style:'margin:0'},s.name,' ',h('span',{class:'pill '+(stateClass[s.state]||'')},s.state==='user'?'you have control':s.state)),
      h('div',{class:'sub'},(s.task||'No task')+(s.steps?(' · step '+s.step+' of '+s.steps):''))),...acts),
    s.needsYou?h('div',{class:'pill warn',style:'margin-top:8px'},'Waiting for your answer'):null,
    s.url?h('div',{class:'sub',style:'margin-top:6px'},'On ',h('a',{href:s.url},s.title||s.url)):null,
    h('h3',{},'Log'),log));
}
app.append(h('h2',{},'Commands'),h('div',{class:'card'},h('pre',{style:'white-space:pre-wrap;margin:0'},D.usage||'')));
)JS";

const char* kAutomations = R"JS(
document.title='Automations';
if(!D.ai){ app.append(top('Automations'),h('div',{class:'card'},'AI features are off. Turn them on in ',h('a',{href:'hifi://settings/ai'},'Settings › AI'),'.')); }
else {
const name=h('input',{placeholder:'Name (optional)'}), when_=h('input',{placeholder:'every day at 8am · weekdays at 9 · every 2 hours · monday 9:30',style:'flex:1'});
const url=h('input',{placeholder:'Page to read first (optional)',style:'flex:1'}), prompt_=h('textarea',{placeholder:'What should happen, e.g. "Summarise the top stories and anything about Melbourne weather"'});
app.append(top('Automations','Prompts Hi-Fi runs on a schedule while it is open. Results land here and in the notch.'),
 h('div',{class:'card'},h('h3',{style:'margin-top:0'},'New automation'),prompt_,h('div',{class:'top',style:'margin:8px 0 0'},name,when_),h('div',{class:'top',style:'margin:8px 0 0'},url,
  h('button',{class:'primary',onclick:()=>{ if(prompt_.value.trim()&&when_.value.trim()) post('add',{name:name.value,prompt:prompt_.value,schedule:when_.value,url:url.value}); }},'Add'))),
 D.error?h('div',{class:'card pill bad'},D.error):null);
for(const a of D.items){
  const res=h('div',{class:'answer',html:a.lastHtml||''});
  app.append(h('div',{class:'card'},
   h('div',{class:'top',style:'margin:0'},h('div',{class:'grow'},h('h2',{style:'margin:0'},a.name),h('div',{class:'sub'},a.describe+(a.url?' · reads '+host(a.url):'')+(a.next?' · next '+new Date(a.next*1000).toLocaleString():''))),
     toggle(a.enabled,v=>post('enable',{id:a.id,on:v})),
     h('button',{onclick:()=>post('run',{id:a.id})},'Run now'),
     h('button',{class:'link danger',onclick:()=>confirmDo('Delete this automation?',()=>post('remove',{id:a.id}))},'Delete')),
   h('div',{class:'sub',style:'margin:8px 0'},a.prompt),
   a.lastRun?h('div',{},h('span',{class:'pill '+(a.lastStatus==='ok'?'ok':a.lastStatus==='running'?'':'bad')},a.lastStatus),' ',when(a.lastRun)):null, res));
}
if(!D.items.length) app.append(empty('No automations yet.'));
}
)JS";

const char* kMemory = R"JS(
document.title='Memory';
const add=h('input',{placeholder:'Something to remember, e.g. "I prefer aisle seats"',style:'flex:1'});
const listBox=h('div',{class:'list'});
for(const m of D.items){
  const t=h('input',{value:m.text,style:'flex:1;border-color:transparent;background:transparent',onchange:()=>post('edit',{id:m.id,text:t.value})});
  listBox.append(h('div',{class:'row'},t,h('span',{class:'sub'},when(m.created)),h('button',{class:'link danger',onclick:()=>post('forget',{id:m.id})},'Forget')));
}
if(!D.items.length) listBox.append(h('div',{class:'row'},empty('Nothing remembered. Say "remember …" in Ask, or add it here.')));
app.append(top('Memory','What Ask knows about you, kept by '+D.source+'. Edit any line; nothing else is remembered.'),
  D.enabled?null:h('div',{class:'card'},'Memory is off in ',h('a',{href:'hifi://settings/ai'},'Settings › AI'),'; nothing new is kept.'),
  h('div',{class:'top'},add,h('button',{class:'primary',onclick:()=>{ if(add.value.trim()) post('add',{text:add.value}); }},'Remember')),listBox);
)JS";

const char* kProjects = R"JS(
document.title='Projects';
const nn=h('input',{placeholder:'Project name'}), ni=h('input',{placeholder:'Instructions for every answer in it (optional)',style:'flex:1'});
app.append(top('Projects','Conversations grouped with standing instructions.'),
  h('div',{class:'top'},nn,ni,h('button',{class:'primary',onclick:()=>{ if(nn.value.trim()) post('add',{name:nn.value,instructions:ni.value}); }},'New project')));
function convs(list){ const l=h('div',{class:'list'}); for(const c of list) l.append(h('div',{class:'row'},h('a',{class:'main',href:'hifi://answer?c='+c.id},h('div',{class:'title'},c.title),h('div',{class:'detail'},when(c.updated)+' · '+c.count+' messages')),
   h('button',{class:'link danger',onclick:()=>post('remove-conversation',{id:c.id})},'Delete')));
  if(!list.length) l.append(h('div',{class:'row sub'},'No conversations yet.')); return l; }
for(const p of D.projects){
  const instr=h('textarea',{value:p.instructions,style:'min-height:60px'});
  app.append(h('div',{class:'card'},h('div',{class:'top',style:'margin:0'},h('h2',{class:'grow',style:'margin:0'},p.name),
     h('button',{onclick:()=>post('start',{project:p.id})},'New conversation'),
     h('button',{class:'link danger',onclick:()=>confirmDo('Delete the project? Its conversations stay.',()=>post('remove',{id:p.id}))},'Delete')),
   h('div',{class:'sub',style:'margin:8px 0 4px'},'Instructions'),instr,h('button',{style:'margin:6px 0 10px',onclick:()=>post('instructions',{id:p.id,text:instr.value})},'Save'),convs(p.conversations)));
}
app.append(h('h2',{},'Other conversations'),convs(D.loose||[]));
)JS";

const char* kAnswer = R"JS(
document.title=D.title||'Ask';
const box=h('div');
function sources(list){ if(!list||!list.length) return null; return h('div',{class:'sources'},list.map(s=>h('a',{class:'source',id:'src'+s.n,href:s.url},h('b',{},'['+s.n+'] '+(s.title||host(s.url))),host(s.url)))); }
for(const m of D.messages){
  if(m.role==='user') box.append(h('div',{class:'msg user'},m.text));
  else box.append(h('div',{class:'msg'},h('div',{class:'answer',html:m.html}),sources(m.sources),
    h('div',{style:'margin-top:6px'},h('button',{class:'link',onclick:()=>post('copy',{text:m.text})},'Copy'),h('button',{class:'link',onclick:()=>post('pin-answer',{conversation:D.id})},'Save to project'))));
}
if(D.busy) box.append(h('div',{class:'msg'},h('div',{class:'answer',html:D.streaming||'<span class="sub">Thinking…</span>'})));
if(D.error) box.append(h('div',{class:'card pill bad'},D.error));
const q=h('input',{placeholder:'Ask a follow-up',style:'flex:1'});
const send=()=>{ if(q.value.trim()) post('follow-up',{conversation:D.id,text:q.value}); };
q.addEventListener('keydown',e=>{ if(e.key==='Enter') send(); });
const proj=h('select',{onchange:e=>post('move',{conversation:D.id,project:e.target.value})},[h('option',{value:''},'No project')].concat((D.projects||[]).map(p=>{const o=h('option',{value:p.id},p.name); if(p.id===D.project)o.selected=true; return o;})));
app.append(top(D.title||'Ask',D.kind==='expedition'?'Expedition: read '+(D.sourceCount||0)+' pages':'',proj,D.busy?h('button',{class:'danger',onclick:()=>post('cancel',{conversation:D.id})},'Stop'):null),box,
  h('div',{class:'ask',style:'margin-top:20px'},q,h('button',{class:'primary',onclick:send},'Ask')));
if(D.busy) setTimeout(()=>post('poll',{conversation:D.id}),700);
window.scrollTo(0,document.body.scrollHeight);
)JS";

const char* kUndo = R"JS(
document.title='Undo bin';
const listBox=h('div',{class:'list'});
for(const e of D.items) listBox.append(h('div',{class:'row'},h('div',{class:'badge',style:'background:#e5484d'},'⌫'),
  h('div',{class:'main'},h('div',{class:'title'},e.count+' item'+(e.count===1?'':'s')+' deleted on '+(e.title||host(e.url))),h('div',{class:'detail'},(e.items||[]).join(' · '))),
  h('span',{class:'sub'},when(e.time)),h('a',{class:'btn',href:e.url},'Open the site'),h('button',{class:'link',onclick:()=>post('remove',{time:e.time})},'Dismiss')));
if(!D.items.length) listBox.append(h('div',{class:'row'},empty('Nothing deleted by an agent in the last '+D.days+' days.')));
app.append(top('Undo bin','What agents deleted, kept '+D.days+' days. A site\'s own trash usually has the items; this page takes you there.'),listBox);
)JS";

const char* kImport = R"JS(
document.title='Import';
const listBox=h('div',{class:'list'});
for(const s of D.sources){
  const what=h('select',{},[['all','Everything'],['bookmarks','Bookmarks'],['history','History'],['spaces','Spaces and pinned tabs']].map(([v,t])=>h('option',{value:v},t)));
  listBox.append(h('div',{class:'row'},badge('https://'+s.browser+'.app',s.browser),h('div',{class:'main'},h('div',{class:'title'},s.label),h('div',{class:'detail'},s.path)),
    s.kind==='arc'?null:what,h('button',{class:'primary',onclick:()=>post('import',{index:s.index,what:s.kind==='arc'?'spaces':what.value})},'Import')));
}
if(!D.sources.length) listBox.append(h('div',{class:'row'},empty('No other browser found. For Arc, copy StorableSidebar.json into Downloads.')));
const path=h('input',{placeholder:'Or a file or profile folder: …/StorableSidebar.json, …/places.sqlite folder, …/Default',style:'flex:1'});
app.append(top('Import','Bookmarks, history, spaces and pinned tabs from another browser.'),
  D.result?h('div',{class:'card'},h('b',{},'Imported: '),D.result):null,listBox,
  h('div',{class:'top',style:'margin-top:12px'},path,h('button',{onclick:()=>{ if(path.value.trim()) post('import-path',{path:path.value}); }},'Import')));
)JS";

const char* kBoosts = R"JS(
document.title='Boosts';
app.append(top('Boosts','Change a site the way you like it: your own CSS and script, zapped elements, a font, a dark filter.',
  D.site?h('button',{class:'primary',onclick:()=>post('zap',{site:D.site})},'Zap an element on '+D.site):null));
const ns=h('input',{placeholder:'example.com',value:D.site||''});
app.append(h('div',{class:'top'},ns,h('button',{onclick:()=>{ if(ns.value.trim()) post('save',{site:ns.value.trim(),css:'',js:'',font:'',dark:false,enabled:true}); }},'New Boost')));
for(const b of D.items){
  const c=h('textarea',{value:b.css,placeholder:'CSS'}), j=h('textarea',{value:b.js,placeholder:'JavaScript, run when the page has loaded'});
  const f=h('input',{value:b.font,placeholder:'Font family (empty: the site\'s)'}); const dk=h('input',{type:'checkbox',checked:b.dark});
  const en=h('input',{type:'checkbox',checked:b.enabled});
  const zl=h('div',{class:'chips'},(b.zapped||[]).map(z=>h('span',{class:'chip',title:'Bring back',onclick:()=>post('unzap',{site:b.site,selector:z})},z+' ✕')));
  app.append(h('div',{class:'card'},h('div',{class:'top',style:'margin:0'},h('h2',{class:'grow',style:'margin:0'},b.site),h('label',{},en,' On'),
    h('button',{class:'link danger',onclick:()=>post('remove',{site:b.site})},'Delete')),
   h('h3',{},'CSS'),c,h('h3',{},'Script'),j,h('div',{class:'top',style:'margin:10px 0'},f,h('label',{},dk,' Dark filter')),
   (b.zapped||[]).length?[h('h3',{},'Zapped'),zl]:null,
   h('button',{class:'primary',onclick:()=>post('save',{site:b.site,css:c.value,js:j.value,font:f.value,dark:dk.checked,enabled:en.checked})},'Save')));
}
if(!D.items.length) app.append(empty('No Boosts yet.'));
)JS";

const char* kShortcuts = R"JS(
document.title='Keyboard shortcuts';
const sel=h('select',{onchange:e=>post('preset',{value:e.target.value})},D.presets.map(p=>{const o=h('option',{value:p},p); if(p===D.preset)o.selected=true; return o;}));
const listBox=h('div',{class:'list'});
for(const b of D.bindings) listBox.append(h('div',{class:'row'},h('div',{class:'main'},b.label),b.keys.map(k=>[h('kbd',{},k),' '])));
app.append(top('Keyboard shortcuts','Preset',sel),listBox);
if(D.preset==='vim') app.append(h('h2',{},'Keys on the page'),h('div',{class:'card'},'Outside text fields: ',
  ...[['j / k','scroll'],['d / u','half page'],['gg / G','top / bottom'],['H / L','back / forward'],['J / K','previous / next tab'],['x / X','close / reopen tab'],['o','command bar'],['t','new tab'],['/','find'],['f','follow a link'],['yy','copy address']].map(([k,t])=>[h('kbd',{},k),' '+t+'  '])));
)JS";

const char* kNotFound = R"JS(
document.title='Not found';
app.append(top('Not found','There is no Hi-Fi page at '+location.href+'.'),h('div',{class:'list'},D.pages.map(p=>h('a',{class:'row',href:p[0]},h('div',{class:'main'},h('div',{class:'title'},p[1]),h('div',{class:'detail'},p[0]))))));
)JS";

const char* scriptFor(const std::string& page)
{
    static const std::map<std::string, const char*> scripts = {
            {"newtab", kNewTab},       {"settings", kSettings},       {"history", kHistory},
            {"bookmarks", kBookmarks}, {"downloads", kDownloads},     {"archive", kArchive},
            {"agents", kAgents},       {"automations", kAutomations}, {"memory", kMemory},
            {"projects", kProjects},   {"answer", kAnswer},           {"undo", kUndo},
            {"import", kImport},       {"boosts", kBoosts},           {"shortcuts", kShortcuts},
    };
    const auto it = scripts.find(page);
    return it == scripts.end() ? nullptr : it->second;
}

std::string safeJson(const Value& v)
{
    std::string s = v.serialize(true);
    // "<" only ever sits inside strings in JSON; written as its escape it can never close the script.
    for (size_t at = 0; (at = s.find('<', at)) != std::string::npos; at += 6)
        s.replace(at, 1, "\\u003c");
    // U+2028/2029 end a line in older JavaScript.
    for (const char* sep : {"\xe2\x80\xa8", "\xe2\x80\xa9"})
        for (size_t at = 0; (at = s.find(sep, at)) != std::string::npos;)
            s.replace(at, 3, std::string(sep) == "\xe2\x80\xa8" ? "\\u2028" : "\\u2029");
    return s;
}

} // namespace

std::string renderPage(const std::string& page, const Value& data, const PageLook& look)
{
    const char* script = scriptFor(page);
    Value d = data;
    std::string name = page;
    if (!script) {
        script = kNotFound;
        name = "notfound";
        Value pages = Value(Value::Array {});
        for (const auto& [url, label] : pageList()) {
            Value p = Value(Value::Array {});
            p.append(url);
            p.append(label);
            pages.append(p);
        }
        d = Value::object();
        d.insert("pages", pages);
    }
    return "<!doctype html><html><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width\">"
           "<meta http-equiv=\"Content-Security-Policy\" content=\"default-src 'none'; img-src * data:; style-src 'unsafe-inline'; "
           "script-src 'unsafe-inline'; connect-src 'none'; form-action 'none'\">"
           "<title>Hi-Fi</title><style>" +
           css(look) + "</style></head><body class=\"" + look.density + "\"><main id=\"app\"></main><script>const D=" +
           safeJson(d) + ";const PAGE=\"" + name + "\";" + kCommon + script + "</script></body></html>";
}

} // namespace hifi
