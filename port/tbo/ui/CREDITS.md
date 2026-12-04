# Tenkaichi Budokai Online: credits for the pictures

The pictures of the Tenkaichi Budokai Online screens (this folder; `tbo/ui/` in a release).

- **The announcer** (`hosts_*.png`): by **MarshallPunk**. (Kept for the PC's look; the Android screens show Raditz.)
- **The fighters and the backdrop** (`raditz.mpg`, `raditz.png`, `raditz_bust.png`, `bg.mpg`, `bg.png`; the names
  kept from Raditz, whom they replaced on 04/12/2026): the Time Nest, the fighter standing at the right and the one
  powering up on the platform behind, three clips made by the project's owner with an image-to-video tool. Cut from
  their white and laid out as in the approved previews by `port/tools/tbo_ninho_films.py`, there-and-back loops of
  12 seconds, MPEG-1 for the decoder of `port/third_party/pl_mpeg` (the PNGs are the fallbacks).
- **The plates and the window** (`kit_bar.png`, `kit_sel.png`, `kit_window.png`): drawn for the port (the leaning
  plates of the game's menus, blue and gold; a navy window).
- **The buttons** (`btn_*.png`): by **pluantoine**, under the
  [Creative Commons Attribution 4.0 International license](https://creativecommons.org/licenses/by/4.0/) (CC BY 4.0).
  Changed for the port: cut out of the sheet, their background removed and scaled; the left and right directions
  combined into one picture (`btn_leftright.png`).

A picture replaced by one of another size: run `python3 port/tools/tbo_sizes.py` (the screens lay the pictures out
by their sizes, `include/menu/tbo_sizes.h`).
- **The storm** (`storm_bolt.png`, `thunder_1.wav` .. `thunder_4.wav`): made for the port. The four lightning bolts
  were drawn for it; the thunder is synthesised from filtered noise by `port/tools/make_thunder.py` (nothing
  recorded). Shown and heard while a fighter is in full power (`src/battle/stg_c.c`, `port/src/gs/storm_snd.c`).

## Z Warriors

The Z Warriors screens' pictures (`zw_*.png`) and the shared Mod Manager kit's pictures (`mm_*.png`) were made for the port.
The CUSTOM tile of the character select is drawn by `port/tools/zw_art/make_custom_chip.py`.
