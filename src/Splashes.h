#ifndef SPLASHES_H
#define SPLASHES_H

// Lines that pass under "Hippy Safari" while the box waits for a visitor. Add or change them freely.
// Up to 99 bytes, letters of Western European languages only (the font has no others).
constexpr const char* SPLASHES[] = {
    "Please do not feed the hippies",
    "The hippies can smell fear. And snacks.",
    "Shhh... one is approaching",
    "Press a button. They will not notice.",
    "Caution: may hug without warning",
    "Observing you observing them",
    "Most sightings occur near free food",
    "Natural habitat: slightly lost",
    "Currently in season: glitter",
    "Remain calm. It is only a costume.",
    "Do not tap on the hippies",
    "No hippies were harmed. Some were tickled.",
    "This species has no concept of Tuesday",
    "If it dances, do not run. Join in.",
    "Rare specimen spotted: someone on time",
    "Their call: \"Have you seen my tent?\"",
    "You are also in the documentary",
    "Migration in progress: to the toilets",
    "Scientists remain confused",
    "But who watches the watchers?",
};
constexpr unsigned SPLASH_COUNT = sizeof(SPLASHES) / sizeof(SPLASHES[0]);

#endif  // SPLASHES_H
