// Copyright 2026 nexiloop
// BSD-3-Clause

#ifndef CUTEFISH_SHELL_NEXILOOP_GREETINGS_H_
#define CUTEFISH_SHELL_NEXILOOP_GREETINGS_H_

#include <array>
#include <ctime>
#include <fstream>
#include <string>

namespace cutefish::shell::nexiloop {

// Greeting 0 is the one shown once setup has finished. The others rotate.
inline constexpr std::array<const char *, 19> kGreetings = {
        "Welcome",
        "Hello",
        "Hey",
        "Good to see you",
        "Bonjour",
        "Hola",
        "Ciao",
        "Hallo",
        "Olá",
        "Hej",
        "Nǐ hǎo",
        "Konnichiwa",
        "Annyeong",
        "Namaste",
        "Salaam",
        "Shalom",
        "Habari",
        "Aloha",
        "nexiloop",
};

inline bool setupFinished(const std::string &marker = "/var/lib/nexiloop/setup-complete")
{
    std::ifstream in(marker);
    return in.good();
}

// `now` is seconds since the epoch. Setup complete locks greeting 0.
inline const char *greetingAt(std::time_t now, bool finished)
{
    if (finished)
        return kGreetings[0];
    const auto hour = now / 3600;
    const auto index = 1 + int(hour % (kGreetings.size() - 1));
    return kGreetings[size_t(index)];
}

} // namespace cutefish::shell::nexiloop

#endif
