# Where parameters go on a device (research for tasks DBX and CXL, 19 Dec 2026)

Ilja, 17 Dec 2026: "do research on placement of parameters and buttons and dials on a VST ... easy to find things".
What plug-in design guides agree on, and how Fortuan uses it.

1. **One lead control per group, shown by size.** The dial you reach for most is bigger and set apart; the rest are smaller and plain.
   Fortuan: one main dial per device gets the larger lit screen, a few key dials (Mix) a normal screen, everything else is a plain dial (`DBX.T`).
2. **Two or three groups per page, grouped by nearness.** Controls that work together sit close; a gap or a frame separates groups.
   More than about three groups on one page reads as a wall: split into tabs.
3. **Signal order, left to right.** What comes in first is on the left, the output (Mix, Level) is last on the right.
   Cortex's Sound tab: Microphone > Model > Pitch and Tone > Output.
4. **The picture takes 40 to 60 % and can be touched.** A display that only shows is a wasted third of the device; the main value should be
   draggable in it (Cortex: drag the dot to blend, press a corner to pick a model).
5. **What starts the sound is first and biggest.** A switch that makes the device work (Cortex's Listen) is on the first tab, large, next to
   the one choice it needs (the microphone), not behind two tabs.
6. **Rare settings go on later tabs**, in the order of how often they are used.

Sources: plugin-builder-docs-public.pages.dev/design/layout-patterns, synthedit.com/guides/panel-design, MathWorks "Design User Interface for Audio Plugin".
