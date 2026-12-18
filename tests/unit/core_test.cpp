#include "controller.h"
#include "language.h"
#include <cstdlib>
#include <iostream>
#define CHECK(x)                                                                                             \
    do {                                                                                                     \
        if (!(x)) {                                                                                          \
            std::cerr << __LINE__ << ": " << #x << '\n';                                                     \
            return EXIT_FAILURE;                                                                             \
        }                                                                                                    \
    } while (false)
int main() {
    using namespace ptd;
    Controller c;
    CHECK(!c.press());
    c.release();
    c.configure(true);
    auto id = c.press();
    CHECK(id);
    CHECK(!c.press());
    CHECK(!c.release());
    CHECK(!c.started(*id));
    id = c.press();
    CHECK(id && c.started(*id));
    CHECK(c.release());
    CHECK(!c.release());
    c.cancel();
    CHECK(!c.result(*id));
    auto next = c.press();
    CHECK(next && next != id);
    CHECK(c.started(*next));
    CHECK(c.release());
    CHECK(c.result(*next));
    CHECK(!c.result(*next));
    CHECK(c.finish(*next));
    CHECK(!c.finish(*next));
    id = c.press();
    CHECK(id && c.started(*id));
    c.pause();
    CHECK(!c.result(*id));
    c.resume(true);
    id = c.press();
    CHECK(id);
    c.deviceLost();
    CHECK(!c.started(*id));
    const std::map<std::string, float> p{{"de", .07f}, {"en", .21f}, {"it", .70f}, {"fr", .02f}};
    auto result = chooseLanguage({"de", "en", "it"}, false, p, 4);
    CHECK(result.code == "it" && !result.uncertain);
    result = chooseLanguage({"de", "en"}, false, p, 4);
    CHECK(result.code == "en" && result.uncertain);
    result = chooseLanguage({"de"}, false, {}, 0);
    CHECK(result.code == "de" && !result.uncertain);
    CHECK(chooseLanguage({}, false, p, 4).code.empty());
    CHECK(chooseLanguage({}, true, {{"de", .5f}, {"en", .5f}}, 4).uncertain);
    c.resume(true);
    id = c.press();
    CHECK(id && c.started(*id));
    CHECK(c.limit());
    CHECK(c.result(*id));
    CHECK(c.finish(*id));
    CHECK(!c.press());
    CHECK(!c.release());
    CHECK(c.press());
    std::cout << "Controller and language tests passed\n";
}
