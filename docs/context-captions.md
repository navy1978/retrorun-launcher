# Systems and Tools descriptions

The optional native illustration panel supports short contextual descriptions:

```xml
<consoleArtwork enabled="true" ...>
  <description name="nes">Nintendo home console and cartridge classics.</description>
</consoleArtwork>
```

Descriptions belong to the existing section `console-artwork.xml`, use its alias resolver, and are translated with launcher catalogs. Default resources cover Tools and configured console/arcade systems. Missing descriptions retain the previous illustration layout. Custom themes can supply their own strings and translations.

The existing right column reserves a fixed three-line band below its artwork, within the configured viewport. List geometry, controls, image aspect and Systems game count remain intact. Font is the existing secondary font; color is `ThemeColors.active` (gold Default, lavender Blue, cyan Green). Text wraps with the existing UTF-8 helper and ends with ellipsis beyond three lines. No paragraph scrolling or transition queue.

Layout and cached text textures update only when content, width, font or palette changes; steady frames only draw cached resources. Textures clear through existing renderer/theme lifecycle. No new dependency or background job.

Native alias/missing/section-reset checks, navigation, application-native-theme and application-animations pass. Native, macOS and ARM builds succeed; Tools captured/inspected at 640×480. A physical candidate is installed for user review; no new hardware frame-rate claim.

Extra reuses the same cached menu renderer, icons and illustrations as Tools.
Its three content actions have independent selection state; Tools retains the
maintenance actions and ends with Logs/About. Catalog Back returns to Extra.
