#include "page_script.h"

#include <cstdio>

namespace hifi {

std::string jsString(const std::string& text)
{
    std::string out = "\"";
    for (unsigned char c : text) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        case '<': out += "\\x3c"; break;
        default:
            if (c < 0x20) {
                char buf[8];
                std::snprintf(buf, sizeof buf, "\\x%02x", c);
                out += buf;
            } else {
                out += char(c);
            }
        }
    }
    return out + "\"";
}

namespace {
// Shared by the scripts: how one element is described.
const char* kDescribe = R"JS(
function hifiDescribe(el) {
  const tag = el.tagName.toLowerCase();
  const type = (el.getAttribute('type') || '').toLowerCase();
  let role = 'other';
  if (tag === 'a') role = 'link';
  else if (tag === 'button' || el.getAttribute('role') === 'button' ||
           (tag === 'input' && ['submit', 'button', 'image', 'reset'].includes(type))) role = 'button';
  else if (tag === 'input' && type === 'checkbox') role = 'checkbox';
  else if (tag === 'input' && type === 'radio') role = 'radio';
  else if (tag === 'input') role = 'input';
  else if (tag === 'textarea' || el.isContentEditable) role = 'textarea';
  else if (tag === 'select') role = 'select';
  const cut = (s, n) => (s || '').replace(/\s+/g, ' ').trim().slice(0, n);
  const r = el.getBoundingClientRect();
  const form = el.closest('form');
  const box = el.closest('form, dialog, [role=dialog], section, article, main') || el.parentElement;
  let label = cut(el.innerText || el.value || el.getAttribute('alt') || el.getAttribute('title'), 120);
  if (role === 'input' || role === 'textarea' || role === 'select' || role === 'checkbox' || role === 'radio') {
    const l = el.labels && el.labels[0];
    label = cut(l ? l.innerText : '', 120);
  }
  return {
    ref: el.getAttribute('data-hifi-ref') || '',
    role: role,
    text: label,
    name: cut([el.getAttribute('aria-label'), el.getAttribute('placeholder'), el.getAttribute('name'), el.id]
              .filter(Boolean).join(' '), 120),
    type: type,
    href: tag === 'a' ? el.href : '',
    value: type === 'password' ? '' : cut(el.value, 200),
    form: form ? cut(form.getAttribute('action') || '', 200) : '',
    context: cut(box ? box.innerText : '', 300),
    rect: [Math.round(r.left), Math.round(r.top), Math.round(r.width), Math.round(r.height)]
  };
}
function hifiFind(ref) { return document.querySelector('[data-hifi-ref="' + ref + '"]'); }
)JS";
} // namespace

std::string snapshotScript(size_t maxText, size_t maxElements)
{
    return std::string("(function(){") + kDescribe + R"JS(
  window.__hifiNext = window.__hifiNext || 1;
  const out = [];
  const seen = document.querySelectorAll(
    'a[href], button, input:not([type=hidden]), textarea, select, [role=button], [contenteditable=""], [contenteditable=true], summary');
  for (const el of seen) {
    if (out.length >= )JS" + std::to_string(maxElements) + R"JS() break;
    const r = el.getBoundingClientRect();
    const style = getComputedStyle(el);
    if (r.width < 2 || r.height < 2 || style.visibility === 'hidden' || style.display === 'none' || el.disabled) continue;
    if (!el.getAttribute('data-hifi-ref')) el.setAttribute('data-hifi-ref', 'e' + (window.__hifiNext++));
    out.push(hifiDescribe(el));
  }
  const text = (document.body ? document.body.innerText : '').replace(/\n{3,}/g, '\n\n').slice(0, )JS" +
           std::to_string(maxText) + R"JS();
  return JSON.stringify({url: location.href, title: document.title, text: text, elements: out,
                         scroll: [Math.round(scrollY), Math.round(document.documentElement.scrollHeight)]});
})())JS";
}

std::string describeScript(const std::string& ref)
{
    return std::string("(function(){") + kDescribe + "const el = hifiFind(" + jsString(ref) + R"JS();
  if (!el) return JSON.stringify({error: 'no element with that ref; take a new snapshot'});
  el.scrollIntoView({block: 'center', inline: 'nearest'});
  return JSON.stringify(hifiDescribe(el));
})())JS";
}

std::string clickScript(const std::string& ref)
{
    return std::string("(function(){") + kDescribe + "const el = hifiFind(" + jsString(ref) + R"JS();
  if (!el) return JSON.stringify({error: 'no element with that ref; take a new snapshot'});
  el.scrollIntoView({block: 'center', inline: 'nearest'});
  const r = el.getBoundingClientRect();
  const at = {bubbles: true, cancelable: true, view: window, clientX: r.left + r.width / 2, clientY: r.top + r.height / 2};
  el.dispatchEvent(new MouseEvent('mouseover', at));
  el.dispatchEvent(new MouseEvent('mousedown', at));
  if (el.focus) el.focus();
  el.dispatchEvent(new MouseEvent('mouseup', at));
  el.click();
  return JSON.stringify({ok: true});
})())JS";
}

std::string typeScript(const std::string& ref, const std::string& text)
{
    return std::string("(function(){") + kDescribe + "const el = hifiFind(" + jsString(ref) + "); const text = " +
           jsString(text) + R"JS(;
  if (!el) return JSON.stringify({error: 'no element with that ref; take a new snapshot'});
  el.scrollIntoView({block: 'center', inline: 'nearest'});
  if (el.focus) el.focus();
  let previous = '';
  if (el.isContentEditable) {
    previous = el.innerText;
    el.innerText = text;
  } else if ('value' in el) {
    previous = el.type === 'password' ? '' : el.value;
    const proto = el.tagName === 'TEXTAREA' ? HTMLTextAreaElement.prototype
                : el.tagName === 'SELECT' ? HTMLSelectElement.prototype : HTMLInputElement.prototype;
    const setter = Object.getOwnPropertyDescriptor(proto, 'value');
    if (setter && setter.set) setter.set.call(el, text); else el.value = text;
  } else {
    return JSON.stringify({error: 'that element takes no text'});
  }
  el.dispatchEvent(new InputEvent('input', {bubbles: true, data: text, inputType: 'insertText'}));
  el.dispatchEvent(new Event('change', {bubbles: true}));
  return JSON.stringify({ok: true, previous: previous});
})())JS";
}

std::string submitScript(const std::string& ref)
{
    return std::string("(function(){") + kDescribe + "const el = hifiFind(" + jsString(ref) + R"JS();
  if (!el) return JSON.stringify({error: 'no element with that ref; take a new snapshot'});
  const form = el.closest('form');
  if (form) {
    if (form.requestSubmit) form.requestSubmit(); else form.submit();
    return JSON.stringify({ok: true});
  }
  const key = {bubbles: true, cancelable: true, key: 'Enter', code: 'Enter', keyCode: 13, which: 13};
  el.dispatchEvent(new KeyboardEvent('keydown', key));
  el.dispatchEvent(new KeyboardEvent('keypress', key));
  el.dispatchEvent(new KeyboardEvent('keyup', key));
  return JSON.stringify({ok: true});
})())JS";
}

std::string scrollScript(double dy)
{
    return "(function(){ window.scrollBy(0, " + std::to_string(dy) +
           "); return JSON.stringify({ok: true, scroll: [Math.round(scrollY), "
           "Math.round(document.documentElement.scrollHeight)]}); })()";
}

} // namespace hifi
