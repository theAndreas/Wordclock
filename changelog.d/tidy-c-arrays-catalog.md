patch

The web console and the simulator's message builder name the fonts right in a build that leaves
a font out.

- **Font names:** a build with one of the `TEXT_SUPPORT_FONT_*` switches off named every font from
  that one on by its neighbour's name. The catalog names all five now, as the clock knows all
  five, and a font that is not built in draws nothing as before.
