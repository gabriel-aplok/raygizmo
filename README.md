# raygizmo

[![ci](https://github.com/gabriel-aplok/raygizmo/actions/workflows/ci.yml/badge.svg)](https://github.com/gabriel-aplok/raygizmo/actions/workflows/ci.yml)

Transform gizmos for raylib. One header file.

Move, rotate, and scale objects with world or local axes, plane handles,
snapping, and pivot modes. It draws on top of the scene and works in windows,
panels, and render textures.

![gallery](docs/screenshots/gallery.png)

## Features

- Translate, rotate, and scale. Any combination, or none.
- World and local space.
- Axis constraints and pivot modes.
- Snapping, Ctrl snapping, and absolute grid snapping.
- Injected input for editors and other toolkits.
- Drag begin and end flags, deltas, and drag values.
- Constant screen size at any distance.
- Render texture and panel support.
- Distance-faded grid and selection bounds.
- Optional X, Y, Z labels.
- Single header. No allocations. raylib and raymath only.

## Quick start

```c
#define RAYGIZMO_IMPLEMENTATION
#include "raygizmo.h"

RgContext gizmo = RgContextDefault();
RgTransform object = RgTransformIdentity();

while (!WindowShouldClose()) {
    Camera3D camera = UpdateMyCamera();
    Rectangle viewport = { 0.0f, 0.0f, (float)GetScreenWidth(), (float)GetScreenHeight() };

    BeginDrawing();
    ClearBackground(DARKGRAY);
    BeginMode3D(camera);

    RgUpdate(&gizmo, &object, camera, viewport);
    DrawCubeV(object.position, (Vector3){ 1.0f, 1.0f, 1.0f }, BLUE);
    RgDraw(&gizmo, object, camera, viewport);

    EndMode3D();
    EndDrawing();
}
```

Call `RgUpdate` and `RgDraw` inside `BeginMode3D`. Update before the object to
avoid a one frame lag.

## Modes

`RgMode` is a bit mask.

```c
gizmo.mode = RG_MODE_TRANSLATE;
gizmo.mode = RG_MODE_ROTATE;
gizmo.mode = RG_MODE_SCALE;
gizmo.mode = RG_MODE_TRANSLATE | RG_MODE_ROTATE;
gizmo.mode = RG_MODE_ALL;
gizmo.mode = RG_MODE_NONE;
```

## Settings

```c
gizmo.space = RG_SPACE_WORLD;   // or RG_SPACE_LOCAL
gizmo.snapping = true;
gizmo.snapAbsolute = false;
gizmo.snapTranslate = 0.5f;
gizmo.snapRotate = 15.0f;
gizmo.snapScale = 0.1f;
gizmo.axisMask = RG_AXIS_ALL;
gizmo.pivot = RG_PIVOT_ORIGIN;  // or RG_PIVOT_WORLD, RG_PIVOT_CENTER
gizmo.pivotPoint = center;      // used by RG_PIVOT_CENTER
```

## Editor input

```c
RgInput input = RgInputDefault();
input.mouse = mouse;
input.mouseDown = leftDown;
input.mousePressed = leftPressed;
input.mouseReleased = leftReleased;
input.snapModifier = ctrlDown;

RgUpdateInput(&gizmo, &object, camera, viewport, input);
```

After each update:

```c
gizmo.changed;
gizmo.dragBegan;
gizmo.dragEnded;
gizmo.deltaPosition;
gizmo.deltaRotation;
gizmo.deltaScale;
gizmo.dragValue;
gizmo.dragValueValid;
```

## Render textures

```c
RenderTexture2D target = LoadRenderTexture(800, 600);
Vector2 surface = { (float)target.texture.width, (float)target.texture.height };
Rectangle viewport = { 0.0f, 0.0f, surface.x, surface.y };

BeginTextureMode(target);
BeginMode3D(camera);
RgUpdate(&gizmo, &object, camera, viewport);
RgDrawEx(&gizmo, object, camera, viewport, surface);
EndMode3D();
EndTextureMode();
```

## Helpers

```c
RgDrawBounds(bounds, camera, viewport, color);
RgDrawGridEx((Vector3){ 0 }, 24, 1.0f, 30.0f, color);
RgDrawInfiniteGrid(camera, 1.0f, 30.0f, color);
```

Labels:

```c
gizmo.style.showLabels = true;
gizmo.style.labelSize = 14.0f;
```

## Build

```sh
xmake
xmake run demo
```

The default targets link a system raylib built with SDL2 and OpenGL. Change
`add_links` in `xmake.lua` for another backend.

Demo controls: `W` `E` `R` for modes, `A` all, `N` none, `X` space, `S` snap,
`Z` absolute snap, `L` labels, `B` bounds, `G` grid, Ctrl for temporary snap.
Right drag orbits. Wheel zooms.

## Tests

```sh
xmake run tests
xmake run drag_tests
```

`drag_tests` needs a display.

## License

zlib. See `LICENSE`.
