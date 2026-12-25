#include "effect.h"

std::vector<Effect>& effects() { static std::vector<Effect> all; return all; }

RegisterEffect::RegisterEffect(Effect e) {
    auto& all = effects();
    auto at = std::find_if(all.begin(), all.end(), [&](const Effect& o) { return std::string(e.name) < o.name; });
    all.insert(at, e);                            // keep the menu alphabetical
}
