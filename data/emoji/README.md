# SphereColorEmoji

Velocity OS's colour emoji font: the Sunpop v2 set, original artwork made for Velocity OS.
1,923 emoji and 2,040 skin-tone variants, plus 47 components (flag letters A–Z, 0–9 # * for keycaps,
lone skin tones, four hair styles): 4,010 pictures.

`SphereColorEmoji.ttf` holds 128 px PNG pictures in `CBDT`/`CBLC` (FreeType, Android, browsers) and
`sbix`, with a `GSUB` table (`ccmp`) that joins ZWJ sequences, skin tones, flags, subdivision flags
(tag sequences) and keycaps into one picture, with or without VS16 (U+FE0F).

Where it is used:

- Velocity OS's own apps and shell (src/text): the emoji font, before Noto Color Emoji and the others.
- Every other app: installed to `<prefix>/share/fonts/velocityos`, with
  `/etc/fonts/conf.d/71-velocityos-emoji.conf` (session/fontconfig) ranking it ahead of the other colour
  emoji fonts but after the text fonts: its grey 0–9, # and * (needed for keycaps) never replace ordinary
  digits.

Credits (`licenses/`): a few keycap characters are drawn from DejaVu Sans, IPA Gothic and FreeSans
outlines; emoji names come from emojibase (MIT).
