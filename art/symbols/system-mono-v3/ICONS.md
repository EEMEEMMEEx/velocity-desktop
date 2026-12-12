# system-mono v3 · Pair

503 monochrome system icons, SVG only, each in two matching variants: `svg/outline/<name>.svg` and `svg/fill/<name>.svg`. Same icon names as v1 and v2.

## Design rules

- **Outline is the default, fill is for emphasis**: use outline in toolbars, lists and next to text; use fill for a selected tab, an active toggle or a swipe action
- **One weight everywhere** (stroke and detail match across the set): stroke 1.85 on a 24×24 grid, round caps and joins, in both variants
- **Optical sizing**: boxy, heavy glyphs are drawn slightly smaller and light, open glyphs slightly larger, so every icon looks the same size in a row
- **Optical centering**: each glyph is nudged toward its visual centre rather than its bounding box, e.g. bottom-heavy glyphs sit a little higher
- **Stable families**: state sets (Wi-Fi, cellular, battery, volume) and badge variants (file-add, bell-off, folder-lock…) share the base glyph's exact size and position, so swapping states never jumps
- **Soft, round, simple** (circle-based motif, soft curves, minimal detail, one family of rules): rounded corners, circle enclosures for status icons, no hairlines
- **Clean overlaps** (an erase layer): slashes, badges and overlapping parts get a gap cut with an SVG `<mask>` instead of touching; mask ids are unique per file (`o-<name>`, `f-<name>`)
- **State icons stay honest**: off/empty states (toggle-off, radio-off, checkbox-off) look the same in both variants; inactive Wi-Fi and cellular bars use 30% opacity
- **Wi-Fi**: three strokes, no dot. Outline is three arcs; fill is a wedge plus two bands. Levels 0 to 3 light up from the inside out
- **Battery**: frameless solid body with a small terminal, the same in both variants. The charge is solid and the empty part is 30% opacity; charging (bolt), saver/eco (leaf) and exclamation are cut out of a full body
- One colour, `currentColor`; change colour with CSS `color:` and size with `width`/`height`. Black and white inside a `<mask>` only control transparency.

v1 (outline, stroke 1.75) and v2 (Soft Solid) are kept unchanged beside this folder.

## Connectivity (31)

`wifi-0`, `wifi-1`, `wifi-2`, `wifi-3`, `wifi-off`, `wifi-lock`, `wifi-exclamation`, `cellular-0`, `cellular-1`, `cellular-2`, `cellular-3`, `cellular-4`, `cellular-off`, `bluetooth`, `bluetooth-off`, `bluetooth-connected`, `airplane`, `ethernet`, `hotspot`, `broadcast`, `antenna`, `nfc`, `vpn`, `globe`, `link`, `link-off`, `usb`, `cast`, `screen-mirror`, `satellite`, `signal-stream`

## Battery & Power (20)

`battery-0`, `battery-25`, `battery-50`, `battery-75`, `battery-100`, `battery-low`, `battery-charging`, `battery-saver`, `battery-exclamation`, `battery-off`, `power`, `power-plug`, `bolt`, `bolt-circle`, `bolt-off`, `restart`, `sleep`, `logout`, `login`, `shutdown`

## Audio (26)

`volume-off`, `volume-mute`, `volume-1`, `volume-2`, `volume-3`, `volume-down`, `volume-up`, `headphones`, `headphones-off`, `earbuds`, `headset`, `microphone`, `microphone-off`, `music-note`, `music-note-single`, `waveform`, `equalizer`, `speaker`, `speaker-wave`, `radio`, `podcast`, `audio-input`, `metronome`, `piano-keys`, `tuning-fork`, `sound-off`

## Media (27)

`play`, `pause`, `stop`, `record`, `play-pause`, `forward`, `backward`, `skip-forward`, `skip-back`, `next-track`, `prev-track`, `play-circle`, `pause-circle`, `stop-circle`, `record-circle`, `shuffle`, `repeat`, `repeat-one`, `eject`, `queue`, `playlist`, `airplay`, `speed`, `captions`, `picture-in-picture`, `film`, `loop`

## Devices (30)

`laptop`, `desktop`, `monitor`, `phone`, `tablet`, `watch`, `keyboard`, `mouse`, `trackpad`, `gamepad`, `printer`, `camera`, `video-camera`, `video-camera-off`, `webcam`, `tv`, `hard-drive`, `ssd`, `usb-drive`, `sd-card`, `cpu`, `memory`, `server`, `router`, `stylus`, `smart-speaker`, `remote`, `display-brightness`, `battery-device`, `vr-headset`

## System (72)

`gear`, `sliders`, `toggle-on`, `toggle-off`, `brightness-low`, `brightness-high`, `dark-mode`, `night-shift`, `do-not-disturb`, `focus`, `lock`, `unlock`, `lock-rotation`, `key`, `shield`, `shield-check`, `shield-off`, `shield-exclamation`, `fingerprint`, `face-scan`, `eye`, `eye-off`, `bell`, `bell-off`, `bell-badge`, `bell-ring`, `clock`, `alarm`, `timer`, `stopwatch`, `hourglass`, `calendar`, `calendar-check`, `location`, `location-arrow`, `compass`, `map`, `user`, `user-circle`, `users`, `user-add`, `user-remove`, `user-check`, `accessibility`, `screen-record`, `screenshot`, `control-center`, `command`, `option-key`, `shift-key`, `control-key`, `escape-key`, `return-key`, `delete-key`, `tab-key`, `space-key`, `app-grid`, `dock`, `menu-bar`, `notification`, `cursor`, `hand-pointer`, `hand-raised`, `sidebar-left`, `sidebar-right`, `window`, `split-view`, `terminal`, `code`, `bug`, `activity`, `gauge`

## Files (50)

`file`, `file-text`, `file-code`, `file-image`, `file-audio`, `file-video`, `file-zip`, `file-add`, `file-remove`, `file-check`, `file-x`, `file-lock`, `file-search`, `file-chart`, `file-spreadsheet`, `files`, `folder`, `folder-open`, `folder-add`, `folder-remove`, `folder-user`, `folder-lock`, `folder-download`, `folder-star`, `archive`, `copy`, `clipboard`, `clipboard-check`, `trash`, `trash-full`, `trash-restore`, `inbox`, `tray-download`, `tray-upload`, `download`, `upload`, `save`, `paperclip`, `bookmark`, `bookmark-fill`, `tag`, `database`, `cloud`, `cloud-upload`, `cloud-download`, `cloud-check`, `cloud-off`, `cloud-sync`, `disk`, `box`

## Editing (57)

`pencil`, `pen-line`, `eraser`, `scissors`, `paste`, `undo`, `redo`, `bold`, `italic`, `underline`, `strikethrough`, `text-size`, `text-cursor`, `align-left`, `align-center`, `align-right`, `align-justify`, `list-bullet`, `list-number`, `checklist`, `indent`, `outdent`, `quote`, `crop`, `rotate-left`, `rotate-right`, `flip-horizontal`, `flip-vertical`, `zoom-in`, `zoom-out`, `search`, `filter`, `filter-lines`, `sort-ascending`, `sort-descending`, `highlighter`, `brush`, `palette`, `eyedropper`, `wand`, `ruler`, `layers`, `selection`, `grid`, `columns`, `rows`, `table`, `image`, `images`, `aperture`, `adjust`, `text-box`, `signature`, `lasso`, `shapes`, `cube`, `pen-nib`

## Interface (55)

`plus`, `minus`, `close`, `check`, `plus-circle`, `minus-circle`, `x-circle`, `check-circle`, `plus-square`, `check-square`, `info`, `help`, `warning`, `error`, `alert-octagon`, `ban`, `more-horizontal`, `more-vertical`, `more-circle`, `menu`, `home`, `refresh`, `sync`, `share`, `share-nodes`, `external-link`, `maximize`, `minimize`, `fullscreen`, `exit-fullscreen`, `star`, `star-fill`, `star-half`, `heart`, `heart-fill`, `flag`, `pin`, `thumbs-up`, `thumbs-down`, `sparkle`, `lightbulb`, `puzzle`, `drag-handle`, `loader`, `radio-on`, `radio-off`, `checkbox-on`, `checkbox-off`, `checkbox-mixed`, `badge-dot`, `crown`, `trophy`, `target`, `history`, `pin-map`

## Arrows (41)

`arrow-right`, `arrow-down`, `arrow-left`, `arrow-up`, `arrow-up-right`, `arrow-down-right`, `arrow-down-left`, `arrow-up-left`, `chevron-right`, `chevron-down`, `chevron-left`, `chevron-up`, `chevrons-right`, `chevrons-down`, `chevrons-left`, `chevrons-up`, `chevron-up-down`, `arrow-circle-right`, `arrow-circle-down`, `arrow-circle-left`, `arrow-circle-up`, `caret-down`, `caret-left`, `caret-up`, `caret-right`, `arrow-turn-up`, `arrow-turn-down`, `arrow-uturn-left`, `arrow-uturn-right`, `arrows-move`, `arrows-swap-horizontal`, `arrows-swap-vertical`, `arrows-expand`, `trend-up`, `trend-down`, `arrow-to-top`, `arrow-to-bottom`, `arrow-to-left`, `arrow-to-right`, `rotate-cw`, `rotate-ccw`

## Communication (23)

`mail`, `mail-open`, `mail-unread`, `send`, `chat`, `chat-dots`, `chat-lines`, `chats`, `phone-call`, `phone-incoming`, `phone-outgoing`, `phone-missed`, `phone-off`, `video-call`, `at-sign`, `contact-card`, `address-book`, `megaphone`, `voicemail`, `rss`, `comment-reply`, `translate`, `qr-code`

## Weather (33)

`sun`, `moon`, `moon-stars`, `cloud-sun`, `cloud-moon`, `cloud-rain`, `cloud-drizzle`, `cloud-heavy-rain`, `cloud-snow`, `cloud-lightning`, `cloud-fog`, `cloud-hail`, `cloud-sun-rain`, `clouds`, `wind`, `snowflake`, `umbrella`, `thermometer`, `thermometer-high`, `thermometer-low`, `droplet`, `humidity`, `sunrise`, `sunset`, `rainbow`, `tornado`, `hurricane`, `haze`, `sparkles`, `leaf`, `flame`, `mountain`, `air-quality`

## Commerce & Places (38)

`cart`, `bag`, `credit-card`, `wallet`, `gift`, `receipt`, `barcode`, `storefront`, `building`, `hospital-cross`, `car`, `bus`, `train`, `bicycle`, `walk`, `anchor`, `coffee`, `fork-knife`, `briefcase`, `book`, `book-open`, `newspaper`, `graduation-cap`, `ticket`, `dollar`, `percent`, `calculator`, `chart-bar`, `chart-line`, `chart-pie`, `plug`, `wrench`, `hammer`, `toolbox`, `paw`, `heart-pulse`, `pill`, `first-aid`
