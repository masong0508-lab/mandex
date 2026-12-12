# DS damaged-wall groups and conservative packed-tile default

Run 48916629293 reported pixel-identical 60/60 levels but a -0.9% median host gain for packed vs byte tile copies, with only 4/60 faster. Restore the proven byte default while retaining the packed experimental switch for native measurements. Successful HUD clipping remains unchanged.

The torn-wall renderer skips groups of four completely hidden cells or four intact wallpaper cells whose horizontal and vertical neighbors all have paper. Partial groups and damaged edges retain the scalar path. Roof accents reject offscreen room bounds before the existing upper-room scan. The standalone intact-group predicate passed 81,920 local C checks under address/undefined-behavior sanitizers. CI compares 72 torn-wall scenes across four levels, three damage patterns and six cameras, plus the existing full frame comparisons. Native performance improvements and full CI are unverified at this commit.
