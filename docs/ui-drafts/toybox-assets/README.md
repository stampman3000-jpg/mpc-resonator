# Toybox source assets

These local raster inputs supply the wooden studies and the working Toybox skin. `make toybox` reads them from this directory. The two generated atlases are optional inputs to the renderer, which can draw fallback knobs and symbols when the PNG files are absent.

- [Plywood diffuse](plywood.jpg) by Rob Tuytel, CC0. [Poly Haven asset](https://polyhaven.com/a/plywood)
- [Fine Grained Wood diffuse](fine-grained-wood.jpg) by Rob Tuytel, CC0. [Poly Haven asset](https://polyhaven.com/a/fine_grained_wood)
- [Hardware atlas](hardware-atlas.png) and [body-shape atlas](shapes-atlas.png), created with built-in ImageGen. The renderer crops the objects and makes the transparent control frames and selected/unselected keys.
- [Fraunces](fraunces.ttf), an optional font input for Painted Lid's wordmark and section headings. [Google Fonts](https://github.com/google/fonts/tree/main/ofl/fraunces) · [SIL Open Font License](https://github.com/google/fonts/blob/main/ofl/fraunces/OFL.txt)

## Texture and font downloads

```sh
curl -fL https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k/plywood/plywood_diff_1k.jpg -o plywood.jpg
curl -fL https://dl.polyhaven.org/file/ph-assets/Textures/jpg/1k/fine_grained_wood/fine_grained_wood_col_1k.jpg -o fine-grained-wood.jpg
curl -fL 'https://raw.githubusercontent.com/google/fonts/main/ofl/fraunces/Fraunces%5BSOFT%2CWONK%2Copsz%2Cwght%5D.ttf' -o fraunces.ttf
```

## ImageGen prompts

### Hardware atlas

```text
Use case: product-mockup. Asset type: transparent sprite atlas of six real handmade controls for a wooden toybox musical instrument interface, to be cropped into individual sprites. Perfectly orthographic camera looking straight down, like a texture atlas, no perspective, six separate isolated objects centered at the six cell centers of a regular 3-column, 2-row grid. Each object entirely inside its cell, with generous clear margins and no overlapping. Top row left old bottle green painted wooden chunky twelve-flute round toy knob with one simple ivory score line pointing straight up, top center worn cherry-red round wooden cap with one pale index line pointing straight up, top right old pale ivory glazed ceramic ribbed round knob with one short dark index line pointing straight up. Bottom row left a short rectangular chalk-white wooden slider handle with a dark line down its center, bottom center small blackened brass round knob with one simple ivory engraved line pointing straight up, bottom right a small oval slate-blue wooden toggle cap with a straight pale index line. Exactly six objects all similar apparent diameter and drawn large. Muted colors, no orange. Quiet soft overhead natural daylight from upper left, tiny real grain, chips, and paint wear, physical product studio photography. Keep flat alpha transparency outside the object silhouettes. No panel, no mounting plate, no tracks, no holes, no printed letters, no numbers, no label text, no watermark, no cast shadow outside the background cutout.
```

### Body-shape atlas

```text
Use case: product-mockup. Asset type: modular transparent sprites for the six keys of a handmade wooden toybox instrument. A single orthographic overhead product photography atlas with exactly six independent miniature pieces, one at the center of each cell of a regular three-column two-row grid, each occupying about 65 percent of its cell width and never crossing a cell edge. Row one left: an oblong worn painted plum-wood xylophone bar with rounded ends, horizontal orientation. Row one middle: a little dull brass handbell viewed from directly above its flat flared silhouette as an embossed chunky toy-shaped brass piece. Row one right: a thin weathered teal-blue steel rectangular plate, upright with rounded corners. Row two left: a little circular toy drum with a flat pale stretched parchment head, dark reddish-brown wood hoop and six brass tacks. Row two center: a short hollow muted sage green painted wooden tube, horizontal, visibly hollow at one end. Row two right: a small dark-blue wooden lyre-shaped string toy with four real pale strings stretched across it. Objects have tasteful hand wear, material grain and softly worn chamfered edges. Studio light from the upper left, restrained colours, flat orthographic overhead presentation, no perspective and no drop shadow outside the silhouettes. Background truly transparent. No text, lettering, labels, border, mat, panel, additional objects or watermark.
```
