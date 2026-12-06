# Image tracking

A scene that finds printed reference images and displays a spinning 3D object
above each one. It uses the [image tracking API](../../docs/api.md#image-tracking)
with `ARImageTarget`, `ARImageTracker` and `ARView.add_image_node()`.

Two printable markers are included. Print them at **150 mm wide** and leave a
small white border:

- [pocketar-sun.png](markers/pocketar-sun.png) displays an orange gem with a halo.
- [pocketar-moon.png](markers/pocketar-moon.png) displays a blue stacked slab.

The sample uses both markers at `physical_width = 0.15`. On Android, ARCore matches
the printed images; on iOS, ARKit does. The marker artwork is intentionally
detailed and high-frequency because ARCore rejects low-detail graphics with
`AR_ERROR_IMAGE_INSUFFICIENT_QUALITY`. If you replace an image, keep the same
aspect ratio, use a detailed high-contrast reference, and set its measured width. On desktop, the synthetic backend places
the same markers in front of the simulated camera so the scene can be developed
without a phone.

## Run

From a release ZIP, unzip `pocketar-image-tracking-<version>.zip`, import
`image_tracking/project.godot` into public Godot 4.7.2+, and press Run.

From a source checkout, build the desktop library first:

```sh
tools/build.sh macos debug
stock godot --editor --path samples/image_tracking
```

The downloaded source ZIP contains no compiled libraries. Build with
`tools/build.sh` or use a release ZIP. On desktop, press **Start AR** and the two
synthetic markers appear in front of the camera. **Show markers** toggles the
printed-marker previews. **Reset AR** starts a new session and recreates the
objects.

On Android, install Google Play Services for AR and grant camera permission when
the sample requests it. On iOS, grant camera permission. If setup fails on
Android, use **Retry setup**; repeated camera denials may require enabling Camera
in app settings.

## How it works

```gdscript
var target := ARImageTarget.new()
target.target_name = "sun"
target.texture = preload("res://markers/pocketar-sun.png")
target.physical_width = 0.15
ar.image_targets = [target]
```

`physical_width` is the measured width of the printed image, not its pixel
width. When `images_changed` reports a new tracker, the sample calls
`ar.add_image_node(tracker)` and adds content below it. Marker-local +X is right,
+Y is up and +Z points out of the printed surface; the content hovers along +Z.
The helper hides content while its marker is not tracked. Objects are removed
when the marker is lost, and the session generation change clears all placements.

Only one reference image per target is needed for this sample. To use your own
image, replace a marker texture, keep its aspect ratio, and set its printed width
in `MARKERS` in [main.gd](main.gd).

## Export

Replace the `com.example.pocketar.imagetracking` identifier and set your iOS
signing team. Both presets are AR Optional and `runnable=false`; launch exports
yourself to avoid editor device polling on the shared host.

Android deployment needs the PocketAR AAR, not only the native `.so`. Build both
variants for the chosen platform from the repository root before exporting:

```sh
tools/build.sh android debug
tools/build.sh android release
mkdir -p build/exports/image-tracking/android
stock godot --headless --path samples/image_tracking --editor --import
stock godot --headless --path samples/image_tracking --install-android-build-template \
    --export-debug Android
```

For iOS, build `ios debug` and `ios release`, export an Xcode project, then sign
and build in Xcode. The sample ships no custom fixture or device runner.
