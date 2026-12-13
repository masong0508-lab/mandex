# Wreck Run streets and structural damage

Bring the reference's readable sequence of street damage, local breaches,
leaning floors, secondary impacts and lingering rubble to Mandex. Keep the
original art direction, Body Sling, powers, optional kit and campaign saves.
Improve all four existing jobs and add two selectable challenges on both
Dreamcast and the offline WebGL build. Use Dawn Express for daylight detail.

## Approaches

The approved approach upgrades the existing streets and their shared simulation.
A standalone daylight district would allow more traffic in one level but leave
the other four streets behind. The requested additional levels should reuse
these improvements with distinct layouts and goals.

## Constraints and checks

Keep impact feedback visible from the sling camera. Make vehicles and street
fixtures respond, show exposed interiors and broken glass, and leave persistent
settled wreckage. Keep fixed simulation steps and bound rendering work during
collapses. The ports can differ in lighting, reflections and fragment count.
Preserve controls and the 2D campaign. Measure the 60 Hz target against the
current build, distinguishing emulator pacing, simulation cost and browser
render time. Test clears, resets, return to campaign, both control schemes
and worst-case destruction. Level names and the exact effect budgets are
implementation choices.
