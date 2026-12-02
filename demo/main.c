#define RAYGIZMO_IMPLEMENTATION
#include "raygizmo.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define WINDOW_WIDTH 1280
#define WINDOW_HEIGHT 800

typedef struct Orbit {
    float yaw;
    float pitch;
    float distance;
    Vector3 target;
} Orbit;

static Camera3D OrbitCamera(Orbit orbit)
{
    Camera3D camera = { 0 };
    camera.target = orbit.target;
    camera.up = (Vector3){ 0.0f, 1.0f, 0.0f };
    camera.fovy = 45.0f;
    camera.projection = CAMERA_PERSPECTIVE;
    float cp = cosf(orbit.pitch);
    camera.position = (Vector3){
        orbit.target.x + sinf(orbit.yaw)*cp*orbit.distance,
        orbit.target.y + sinf(orbit.pitch)*orbit.distance,
        orbit.target.z + cosf(orbit.yaw)*cp*orbit.distance
    };
    return camera;
}

static void OrbitUpdate(Orbit *orbit)
{
    if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
        Vector2 delta = GetMouseDelta();
        orbit->yaw -= delta.x*0.006f;
        orbit->pitch += delta.y*0.006f;
        orbit->pitch = fmaxf(-1.25f, fminf(1.35f, orbit->pitch));
    }
    float wheel = GetMouseWheelMove();
    if (wheel != 0.0f) {
        orbit->distance *= 1.0f - wheel*0.1f;
        orbit->distance = fmaxf(3.0f, fminf(40.0f, orbit->distance));
    }
}

static void DrawBackground(Camera3D camera, bool grid)
{
    DrawPlane((Vector3){ 0.0f, 0.0f, 0.0f }, (Vector2){ 80.0f, 80.0f }, (Color){ 40, 42, 48, 255 });
    if (grid) RgDrawInfiniteGrid(camera, 1.0f, 30.0f, (Color){ 66, 68, 76, 170 });
}

static void DrawTransformBox(RgTransform transform, Color color);

static BoundingBox TransformBounds(RgTransform transform)
{
    Vector3 half = { transform.scale.x*0.5f, transform.scale.y*0.5f, transform.scale.z*0.5f };
    BoundingBox bounds;
    bounds.min = Vector3Subtract(transform.position, half);
    bounds.max = Vector3Add(transform.position, half);
    return bounds;
}

static void DrawPanel(RenderTexture2D panel, const RgContext *ctx, RgTransform transform)
{
    Camera3D camera = { 0 };
    camera.position = (Vector3){ 4.2f, 3.4f, 5.4f };
    camera.target = (Vector3){ 0.0f, 1.4f, 0.0f };
    camera.up = (Vector3){ 0.0f, 1.0f, 0.0f };
    camera.fovy = 45.0f;
    camera.projection = CAMERA_PERSPECTIVE;

    Vector2 size = { (float)panel.texture.width, (float)panel.texture.height };
    Rectangle viewport = { 0.0f, 0.0f, size.x, size.y };

    BeginTextureMode(panel);
    ClearBackground((Color){ 24, 26, 32, 255 });
    BeginMode3D(camera);
    DrawPlane((Vector3){ 0.0f, 0.0f, 0.0f }, (Vector2){ 30.0f, 30.0f }, (Color){ 40, 42, 48, 255 });
    RgDrawInfiniteGrid(camera, 1.0f, 12.0f, (Color){ 66, 68, 76, 150 });
    DrawTransformBox(transform, (Color){ 122, 130, 144, 255 });
    RgDrawEx(ctx, transform, camera, viewport, size);
    EndMode3D();
    EndTextureMode();
}

static void DrawTransformBox(RgTransform transform, Color color)
{
    rlPushMatrix();
    rlMultMatrixf(MatrixToFloat(RgTransformToMatrix(transform)));
    DrawCubeV((Vector3){ 0.0f, 0.0f, 0.0f }, (Vector3){ 1.0f, 1.0f, 1.0f }, color);
    rlPopMatrix();
}

static const char *ModeName(RgMode mode)
{
    if (mode == RG_MODE_NONE) return "NONE";
    if (mode == RG_MODE_ALL) return "ALL";
    if (mode == RG_MODE_TRANSLATE) return "TRANSLATE";
    if (mode == RG_MODE_ROTATE) return "ROTATE";
    if (mode == RG_MODE_SCALE) return "SCALE";
    return "MIXED";
}

static void DrawHud(const RgContext *ctx, RgTransform transform, Rectangle viewport)
{
    (void)viewport;
    DrawRectangle(16, 16, 280, 172, (Color){ 18, 18, 22, 210 });
    DrawRectangleLines(16, 16, 280, 172, (Color){ 60, 62, 70, 255 });
    DrawText("raygizmo", 30, 28, 24, RAYWHITE);
    DrawText(TextFormat("mode   %s", ModeName(ctx->mode)), 30, 64, 16, (Color){ 190, 192, 200, 255 });
    DrawText(TextFormat("space  %s", ctx->space == RG_SPACE_WORLD ? "world" : "local"), 30, 84, 16, (Color){ 190, 192, 200, 255 });
    DrawText(TextFormat("snap   %s%s", ctx->snapping ? "on" : "off", ctx->snapAbsolute ? "  abs" : ""), 30, 104, 16, (Color){ 190, 192, 200, 255 });
    DrawText(TextFormat("%.2f  %.2f  %.2f", transform.position.x, transform.position.y, transform.position.z), 30, 128, 16, (Color){ 140, 142, 150, 255 });
    DrawText(TextFormat("%.2f  %.2f  %.2f", transform.scale.x, transform.scale.y, transform.scale.z), 30, 146, 16, (Color){ 140, 142, 150, 255 });
    if (ctx->dragValueValid) {
        DrawText(TextFormat("value  %.2f", ctx->dragValue), 30, 164, 16, (Color){ 255, 214, 92, 255 });
    }

    const char *help = "W/E/R mode  A all  N none  X space  S snap  Z abs  L labels  G grid  B bounds  ctrl snap  right orbit  wheel zoom";
    DrawText(help, 16, WINDOW_HEIGHT - 30, 16, (Color){ 180, 182, 190, 255 });
}

static int RunInteractive(void)
{
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE);
    InitWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "raygizmo");
    SetTargetFPS(60);

    Orbit orbit = { 0.72f, 0.42f, 11.0f, (Vector3){ 0.0f, 1.4f, 0.0f } };
    RgContext ctx = RgContextDefault();
    RgTransform transform = RgTransformIdentity();
    transform.position = (Vector3){ 0.0f, 1.5f, 0.0f };
    transform.scale = (Vector3){ 1.1f, 1.1f, 1.1f };
    bool grid = true;
    bool showBounds = false;
    RenderTexture2D panel = LoadRenderTexture(360, 240);
    SetTextureFilter(panel.texture, TEXTURE_FILTER_BILINEAR);

    while (!WindowShouldClose()) {
        if (IsKeyPressed(KEY_W)) ctx.mode = RG_MODE_TRANSLATE;
        if (IsKeyPressed(KEY_E)) ctx.mode = RG_MODE_ROTATE;
        if (IsKeyPressed(KEY_R)) ctx.mode = RG_MODE_SCALE;
        if (IsKeyPressed(KEY_A)) ctx.mode = RG_MODE_ALL;
        if (IsKeyPressed(KEY_N)) ctx.mode = RG_MODE_NONE;
        if (IsKeyPressed(KEY_X)) ctx.space = (ctx.space == RG_SPACE_WORLD) ? RG_SPACE_LOCAL : RG_SPACE_WORLD;
        if (IsKeyPressed(KEY_S)) ctx.snapping = !ctx.snapping;
        if (IsKeyPressed(KEY_G)) grid = !grid;
        if (IsKeyPressed(KEY_L)) ctx.style.showLabels = !ctx.style.showLabels;
        if (IsKeyPressed(KEY_Z)) ctx.snapAbsolute = !ctx.snapAbsolute;
        if (IsKeyPressed(KEY_B)) showBounds = !showBounds;
        if (IsKeyPressed(KEY_F)) {
            transform = RgTransformIdentity();
            transform.position = (Vector3){ 0.0f, 1.5f, 0.0f };
            transform.scale = (Vector3){ 1.1f, 1.1f, 1.1f };
            orbit = (Orbit){ 0.72f, 0.42f, 11.0f, (Vector3){ 0.0f, 1.4f, 0.0f } };
        }

        OrbitUpdate(&orbit);
        Camera3D camera = OrbitCamera(orbit);
        Rectangle viewport = { 0.0f, 0.0f, (float)GetScreenWidth(), (float)GetScreenHeight() };

        DrawPanel(panel, &ctx, transform);
        BeginDrawing();
        ClearBackground((Color){ 26, 28, 34, 255 });
        BeginMode3D(camera);
        DrawBackground(camera, grid);
        RgUpdate(&ctx, &transform, camera, viewport);
        DrawTransformBox(transform, (Color){ 122, 130, 144, 255 });
        RgDraw(&ctx, transform, camera, viewport);
        if (showBounds) RgDrawBounds(TransformBounds(transform), camera, viewport, (Color){ 180, 190, 210, 150 });
        EndMode3D();

        int panelSize = 240;
        int panelX = GetScreenWidth() - panelSize - 16;
        DrawTextureRec(panel.texture, (Rectangle){ 0.0f, 0.0f, (float)panel.texture.width, -(float)panel.texture.height },
                       (Vector2){ (float)panelX, 16.0f }, WHITE);
        DrawRectangleLines(panelX, 16, panelSize, 160, (Color){ 70, 72, 80, 255 });
        DrawText("render texture", panelX + 6, 22, 14, (Color){ 180, 182, 190, 230 });

        DrawHud(&ctx, transform, viewport);
        EndDrawing();
    }

    UnloadRenderTexture(panel);
    CloseWindow();
    return 0;
}

static void DrawShowcase(const RgTransform *transforms, const RgContext *contexts, int count, Camera3D camera, Rectangle viewport)
{
    DrawBackground(camera, true);
    for (int i = 0; i < count; i++) {
        DrawTransformBox(transforms[i], (Color){ 122, 130, 144, 255 });
    }
    for (int i = 0; i < count; i++) {
        RgDraw(&contexts[i], transforms[i], camera, viewport);
    }
}

static int RunShots(void)
{
    char launchDir[1024] = { 0 };
    strncpy(launchDir, GetWorkingDirectory(), sizeof(launchDir) - 1);

    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "raygizmo");
    ChangeDirectory(launchDir);
    SetTargetFPS(30);

    RenderTexture2D panel = LoadRenderTexture(360, 240);
    SetTextureFilter(panel.texture, TEXTURE_FILTER_BILINEAR);

    char dirDocs[1200];
    char dirShots[1200];
    snprintf(dirDocs, sizeof(dirDocs), "%s/docs", launchDir);
    snprintf(dirShots, sizeof(dirShots), "%s/docs/screenshots", launchDir);
    MakeDirectory(dirDocs);
    MakeDirectory(dirShots);

    Rectangle viewport = { 0.0f, 0.0f, (float)WINDOW_WIDTH, (float)WINDOW_HEIGHT };
    Orbit galleryOrbit = { 0.55f, 0.34f, 13.0f, (Vector3){ 0.0f, 1.3f, 0.0f } };
    Orbit closeOrbit = { 0.62f, 0.28f, 7.0f, (Vector3){ 0.0f, 1.5f, 0.0f } };

    RgTransform transforms[3];
    RgContext contexts[3];
    for (int i = 0; i < 3; i++) {
        transforms[i] = RgTransformIdentity();
        transforms[i].position = (Vector3){ (float)(i - 1)*3.2f, 1.5f, 0.0f };
        transforms[i].scale = (Vector3){ 0.9f, 0.9f, 0.9f };
        contexts[i] = RgContextDefault();
        contexts[i].mode = (i == 0) ? RG_MODE_TRANSLATE : (i == 1) ? RG_MODE_ROTATE : RG_MODE_SCALE;
        contexts[i].enabled = true;
    }

    const char *names[4] = { "translate", "rotate", "scale", "all" };
    const RgMode shotModes[4] = { RG_MODE_TRANSLATE, RG_MODE_ROTATE, RG_MODE_SCALE, RG_MODE_ALL };

    for (int shot = 0; shot < 5; shot++) {
        Camera3D camera = OrbitCamera(shot == 0 ? galleryOrbit : closeOrbit);
        int frames = 2;
        for (int frame = 0; frame < frames; frame++) {
            if (shot == 0) DrawPanel(panel, &contexts[0], transforms[0]);
            BeginDrawing();
            ClearBackground((Color){ 26, 28, 34, 255 });
            BeginMode3D(camera);
            if (shot == 0) {
                DrawShowcase(transforms, contexts, 3, camera, viewport);
            } else {
                RgContext one = RgContextDefault();
                one.mode = shotModes[shot - 1];
                one.style.showLabels = (one.mode == RG_MODE_ALL);
                RgTransform t = transforms[1];
                t.position = (Vector3){ 0.0f, 1.5f, 0.0f };
                DrawShowcase(&t, &one, 1, camera, viewport);
            }
            EndMode3D();

            if (shot == 0) {
                DrawTextureRec(panel.texture, (Rectangle){ 0.0f, 0.0f, (float)panel.texture.width, -(float)panel.texture.height },
                               (Vector2){ (float)WINDOW_WIDTH - 376.0f, 16.0f }, WHITE);
                DrawRectangleLines(WINDOW_WIDTH - 376, 16, 360, 240, (Color){ 70, 72, 80, 255 });
            }

            DrawText("raygizmo", 28, 24, 28, RAYWHITE);
            DrawText(shot == 0 ? "translate  rotate  scale" : names[shot - 1], 28, 62, 20, (Color){ 180, 182, 190, 255 });
            DrawText("single header transform gizmos for raylib", 28, WINDOW_HEIGHT - 36, 16, (Color){ 150, 152, 160, 255 });
            if (frame == frames - 1) {
                rlDrawRenderBatchActive();
                char path[1400];
                snprintf(path, sizeof(path), "%s/%s.png", dirShots, shot == 0 ? "gallery" : names[shot - 1]);
                TakeScreenshot(path);
            }
            EndDrawing();
        }
    }

    UnloadRenderTexture(panel);
    CloseWindow();
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 && strcmp(argv[1], "--shots") == 0) return RunShots();
    return RunInteractive();
}
