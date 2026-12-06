// Hi-Fi: the scripts an agent's actions run in a page. Each returns a JSON string.
#pragma once
#include <string>

namespace hifi {

// A JavaScript string literal.
std::string jsString(const std::string& text);
// {url,title,text,elements:[{ref,role,text,name,type,href,value,form,context,rect:[x,y,w,h]}]}:
// what can be read and acted on. Elements get a data-hifi-ref the other scripts find them by.
std::string snapshotScript(size_t maxText = 6000, size_t maxElements = 250);
// One element, scrolled into view: the same fields, or {"error":…}.
std::string describeScript(const std::string& ref);
// {"ok":true} | {"error":…}
std::string clickScript(const std::string& ref);
// Sets the field's value as typing would; {"ok":true,"previous":…}.
std::string typeScript(const std::string& ref, const std::string& text);
// Submits the form the element is in (Enter in a field).
std::string submitScript(const std::string& ref);
std::string scrollScript(double dy);

} // namespace hifi
