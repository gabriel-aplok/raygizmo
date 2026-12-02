#define RAYGIZMO_IMPLEMENTATION
#include "raygizmo.h"

#include <math.h>
#include <stdio.h>

static int failures = 0;

#define CHECK(cond) do { \
    if (!(cond)) { \
        printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
        failures++; \
    } \
} while (0)

#define CHECK_NEAR(a, b, eps) do { \
    float _a = (a); \
    float _b = (b); \
    if (fabsf(_a - _b) > (eps)) { \
        printf("FAIL %s:%d  %s = %.6f, expected %.6f\n", __FILE__, __LINE__, #a, _a, _b); \
        failures++; \
    } \
} while (0)

typedef struct Rig {
    Camera3D camera;
    Rectangle viewport;
    RgContext ctx;
    RgTransform transform;
} Rig;

static Rig rig_new(RgMode mode)
{
    Rig rig = { 0 };
    rig.camera.position = (Vector3){ 0.0f, 0.0f, 10.0f };
    rig.camera.target = (Vector3){ 0.0f, 0.0f, 0.0f };
    rig.camera.up = (Vector3){ 0.0f, 1.0f, 0.0f };
    rig.camera.fovy = 45.0f;
    rig.camera.projection = CAMERA_PERSPECTIVE;
    rig.viewport = (Rectangle){ 0.0f, 0.0f, 800.0f, 600.0f };
    rig.ctx = RgContextDefault();
    rig.ctx.mode = mode;
    rig.transform = RgTransformIdentity();
    return rig;
}

static Vector2 screen_point(Rig *rig, Vector3 world)
{
    return rg_world_to_screen(world, rig->camera, rig->viewport);
}

static void drag_translate_axis(void)
{
    Rig rig = rig_new(RG_MODE_TRANSLATE);
    Vector3 axes[3];
    rg_axes(rig.transform, rig.ctx.space, axes);
    Vector2 start = screen_point(&rig, (Vector3){ 1.0f, 0.0f, 0.0f });
    Vector2 end = screen_point(&rig, (Vector3){ 2.0f, 0.0f, 0.0f });
    rg_begin_drag(&rig.ctx, rig.transform, rig.transform.position, rig.camera, rig.viewport, start, RG_HANDLE_X, axes, rig.ctx.mode);
    rg_apply_drag(&rig.ctx, &rig.transform, rig.camera, rig.viewport, end);
    CHECK_NEAR(rig.transform.position.x, 1.0f, 0.02f);
    CHECK_NEAR(rig.transform.position.y, 0.0f, 0.02f);
    CHECK_NEAR(rig.transform.position.z, 0.0f, 0.02f);
}

static void drag_translate_snap(void)
{
    Rig rig = rig_new(RG_MODE_TRANSLATE);
    rig.ctx.snapping = true;
    rig.ctx.snapTranslate = 0.5f;
    Vector3 axes[3];
    rg_axes(rig.transform, rig.ctx.space, axes);
    Vector2 start = screen_point(&rig, (Vector3){ 1.0f, 0.0f, 0.0f });
    Vector2 end = screen_point(&rig, (Vector3){ 2.24f, 0.0f, 0.0f });
    rg_begin_drag(&rig.ctx, rig.transform, rig.transform.position, rig.camera, rig.viewport, start, RG_HANDLE_X, axes, rig.ctx.mode);
    rg_apply_drag(&rig.ctx, &rig.transform, rig.camera, rig.viewport, end);
    CHECK_NEAR(rig.transform.position.x, 1.0f, 0.03f);
}

static void drag_translate_plane(void)
{
    Rig rig = rig_new(RG_MODE_TRANSLATE);
    Vector3 axes[3];
    rg_axes(rig.transform, rig.ctx.space, axes);
    Vector2 start = screen_point(&rig, (Vector3){ 0.3f, 0.3f, 0.0f });
    Vector2 end = screen_point(&rig, (Vector3){ 1.3f, 0.3f, 0.0f });
    rg_begin_drag(&rig.ctx, rig.transform, rig.transform.position, rig.camera, rig.viewport, start, RG_HANDLE_XY, axes, rig.ctx.mode);
    rg_apply_drag(&rig.ctx, &rig.transform, rig.camera, rig.viewport, end);
    CHECK_NEAR(rig.transform.position.x, 1.0f, 0.03f);
    CHECK_NEAR(rig.transform.position.y, 0.0f, 0.03f);
}

static void drag_rotate_z(void)
{
    Rig rig = rig_new(RG_MODE_ROTATE);
    Vector3 axes[3];
    rg_axes(rig.transform, rig.ctx.space, axes);
    Vector2 start = screen_point(&rig, (Vector3){ 1.0f, 0.0f, 0.0f });
    Vector2 end = screen_point(&rig, (Vector3){ cosf(30.0f*DEG2RAD), sinf(30.0f*DEG2RAD), 0.0f });
    rg_begin_drag(&rig.ctx, rig.transform, rig.transform.position, rig.camera, rig.viewport, start, RG_HANDLE_Z, axes, rig.ctx.mode);
    rg_apply_drag(&rig.ctx, &rig.transform, rig.camera, rig.viewport, end);
    Vector3 x = Vector3RotateByQuaternion((Vector3){ 1.0f, 0.0f, 0.0f }, rig.transform.rotation);
    CHECK_NEAR(x.x, cosf(30.0f*DEG2RAD), 0.03f);
    CHECK_NEAR(x.y, sinf(30.0f*DEG2RAD), 0.03f);
}

static void drag_scale_axis(void)
{
    Rig rig = rig_new(RG_MODE_SCALE);
    Vector3 axes[3];
    rg_axes(rig.transform, rig.ctx.space, axes);
    Vector2 start = screen_point(&rig, (Vector3){ 2.0f, 0.0f, 0.0f });
    Vector2 end = screen_point(&rig, (Vector3){ 3.0f, 0.0f, 0.0f });
    rg_begin_drag(&rig.ctx, rig.transform, rig.transform.position, rig.camera, rig.viewport, start, RG_HANDLE_X, axes, rig.ctx.mode);
    rg_apply_drag(&rig.ctx, &rig.transform, rig.camera, rig.viewport, end);
    CHECK_NEAR(rig.transform.scale.x, 1.5f, 0.04f);
    CHECK_NEAR(rig.transform.scale.y, 1.0f, 1e-4f);
    CHECK_NEAR(rig.transform.scale.z, 1.0f, 1e-4f);
}

static void drag_scale_uniform(void)
{
    Rig rig = rig_new(RG_MODE_SCALE);
    Vector3 axes[3];
    rg_axes(rig.transform, rig.ctx.space, axes);
    Vector2 center = screen_point(&rig, rig.transform.position);
    Vector2 start = { center.x + 50.0f, center.y };
    Vector2 end = { center.x + 100.0f, center.y };
    rg_begin_drag(&rig.ctx, rig.transform, rig.transform.position, rig.camera, rig.viewport, start, RG_HANDLE_UNIFORM, axes, rig.ctx.mode);
    rg_apply_drag(&rig.ctx, &rig.transform, rig.camera, rig.viewport, end);
    CHECK_NEAR(rig.transform.scale.x, 2.0f, 0.02f);
    CHECK_NEAR(rig.transform.scale.y, 2.0f, 0.02f);
    CHECK_NEAR(rig.transform.scale.z, 2.0f, 0.02f);
}

static void pick_handles(void)
{
    Rig rig = rig_new(RG_MODE_TRANSLATE);
    Vector3 axes[3];
    rg_axes(rig.transform, rig.ctx.space, axes);
    float s = rig.ctx.style.axisLength*rg_world_per_pixel(rig.transform.position, rig.camera, rig.viewport);

    Vector2 onX = screen_point(&rig, (Vector3){ s*0.6f, 0.0f, 0.0f });
    RgMode picked = RG_MODE_NONE;
    CHECK_NEAR((float)rg_pick(&rig.ctx, rig.transform, rig.camera, rig.viewport, onX, s, axes, &picked), (float)RG_HANDLE_X, 0.0f);
    CHECK(picked == RG_MODE_TRANSLATE);

    Vector2 onPlane = screen_point(&rig, (Vector3){ s*0.5f, s*0.5f, 0.0f });
    CHECK_NEAR((float)rg_pick(&rig.ctx, rig.transform, rig.camera, rig.viewport, onPlane, s, axes, &picked), (float)RG_HANDLE_XY, 0.0f);
    CHECK(picked == RG_MODE_TRANSLATE);

    rig.ctx.mode = RG_MODE_ROTATE;
    float diag = s*0.70710678f;
    Vector2 onRing = screen_point(&rig, (Vector3){ diag, diag, 0.0f });
    CHECK_NEAR((float)rg_pick(&rig.ctx, rig.transform, rig.camera, rig.viewport, onRing, s, axes, &picked), (float)RG_HANDLE_Z, 0.0f);
    CHECK(picked == RG_MODE_ROTATE);

    rig.ctx.mode = RG_MODE_SCALE;
    Vector2 atCenter = screen_point(&rig, rig.transform.position);
    CHECK_NEAR((float)rg_pick(&rig.ctx, rig.transform, rig.camera, rig.viewport, atCenter, s, axes, &picked), (float)RG_HANDLE_UNIFORM, 0.0f);
    CHECK(picked == RG_MODE_SCALE);

    Vector2 onScaleX = screen_point(&rig, (Vector3){ s*0.8f, 0.0f, 0.0f });
    CHECK_NEAR((float)rg_pick(&rig.ctx, rig.transform, rig.camera, rig.viewport, onScaleX, s, axes, &picked), (float)RG_HANDLE_X, 0.0f);
    CHECK(picked == RG_MODE_SCALE);

    rig.ctx.mode = RG_MODE_ALL;
    CHECK_NEAR((float)rg_pick(&rig.ctx, rig.transform, rig.camera, rig.viewport, onRing, s, axes, &picked), (float)RG_HANDLE_Z, 0.0f);
    CHECK(picked == RG_MODE_ROTATE);

    rig.ctx.mode = RG_MODE_NONE;
    CHECK_NEAR((float)rg_pick(&rig.ctx, rig.transform, rig.camera, rig.viewport, onScaleX, s, axes, &picked), (float)RG_HANDLE_NONE, 0.0f);
    CHECK(picked == RG_MODE_NONE);
}

static void drag_rotate_snap(void)
{
    Rig rig = rig_new(RG_MODE_ROTATE);
    rig.ctx.snapping = true;
    rig.ctx.snapRotate = 15.0f;
    Vector3 axes[3];
    rg_axes(rig.transform, rig.ctx.space, axes);
    Vector2 start = screen_point(&rig, (Vector3){ 1.0f, 0.0f, 0.0f });
    Vector2 end = screen_point(&rig, (Vector3){ cosf(22.0f*DEG2RAD), sinf(22.0f*DEG2RAD), 0.0f });
    rg_begin_drag(&rig.ctx, rig.transform, rig.transform.position, rig.camera, rig.viewport, start, RG_HANDLE_Z, axes, rig.ctx.mode);
    rg_apply_drag(&rig.ctx, &rig.transform, rig.camera, rig.viewport, end);
    Vector3 x = Vector3RotateByQuaternion((Vector3){ 1.0f, 0.0f, 0.0f }, rig.transform.rotation);
    CHECK_NEAR(x.x, cosf(15.0f*DEG2RAD), 0.03f);
    CHECK_NEAR(x.y, sinf(15.0f*DEG2RAD), 0.03f);
}


static void input_translate_x(void)
{
    Rig rig = rig_new(RG_MODE_TRANSLATE);
    Vector2 start = screen_point(&rig, (Vector3){ 1.0f, 0.0f, 0.0f });
    Vector2 end = screen_point(&rig, (Vector3){ 2.0f, 0.0f, 0.0f });

    RgInput input = { 0 };
    input.mouse = start;
    input.mouseDown = true;
    input.mousePressed = true;
    RgUpdateInput(&rig.ctx, &rig.transform, rig.camera, rig.viewport, input);
    CHECK(rig.ctx.dragBegan);
    CHECK(!rig.ctx.dragEnded);
    CHECK(RgIsDragging(&rig.ctx));

    input.mouse = end;
    input.mousePressed = false;
    RgUpdateInput(&rig.ctx, &rig.transform, rig.camera, rig.viewport, input);
    CHECK(!rig.ctx.dragBegan);
    CHECK_NEAR(rig.transform.position.x, 1.0f, 0.05f);
    CHECK_NEAR(rig.ctx.deltaPosition.x, 1.0f, 0.05f);
    CHECK(rig.ctx.dragValueValid);

    input.mouseDown = false;
    input.mouseReleased = true;
    RgUpdateInput(&rig.ctx, &rig.transform, rig.camera, rig.viewport, input);
    CHECK(rig.ctx.dragEnded);
    CHECK(!RgIsDragging(&rig.ctx));
}

static void axis_constraints(void)
{
    Rig rig = rig_new(RG_MODE_TRANSLATE);
    rig.ctx.axisMask = RG_AXIS_Y | RG_AXIS_Z;
    Vector3 axes[3];
    rg_axes(rig.transform, rig.ctx.space, axes);
    float s = rig.ctx.style.axisLength*rg_world_per_pixel(rig.transform.position, rig.camera, rig.viewport);
    RgMode picked = RG_MODE_NONE;

    Vector2 onX = screen_point(&rig, (Vector3){ s*0.6f, 0.0f, 0.0f });
    CHECK(rg_pick(&rig.ctx, rig.transform, rig.camera, rig.viewport, onX, s, axes, &picked) == RG_HANDLE_NONE);
    CHECK(picked == RG_MODE_NONE);

    Vector2 onY = screen_point(&rig, (Vector3){ 0.0f, s*0.6f, 0.0f });
    CHECK(rg_pick(&rig.ctx, rig.transform, rig.camera, rig.viewport, onY, s, axes, &picked) == RG_HANDLE_Y);
    CHECK(picked == RG_MODE_TRANSLATE);
}

static void pivot_rotation(void)
{
    Rig rig = rig_new(RG_MODE_ROTATE);
    rig.ctx.pivot = RG_PIVOT_WORLD;
    rig.transform.position = (Vector3){ 2.0f, 0.0f, 0.0f };
    Vector3 pivot = rg_pivot_position(&rig.ctx, rig.transform);
    Vector3 axes[3];
    rg_axes(rig.transform, rig.ctx.space, axes);
    Vector2 start = screen_point(&rig, (Vector3){ 1.0f, 0.0f, 0.0f });
    Vector2 end = screen_point(&rig, (Vector3){ 0.0f, 1.0f, 0.0f });
    rg_begin_drag(&rig.ctx, rig.transform, pivot, rig.camera, rig.viewport, start, RG_HANDLE_Z, axes, RG_MODE_ROTATE);
    rg_apply_drag(&rig.ctx, &rig.transform, rig.camera, rig.viewport, end);
    CHECK_NEAR(rig.transform.position.x, 0.0f, 0.05f);
    CHECK_NEAR(rig.transform.position.y, 2.0f, 0.05f);
    CHECK_NEAR(rig.ctx.dragValue, 90.0f, 2.0f);
}

static void scale_plane_drag(void)
{
    Rig rig = rig_new(RG_MODE_SCALE);
    Vector3 axes[3];
    rg_axes(rig.transform, rig.ctx.space, axes);
    float s = rig.ctx.style.axisLength*rg_world_per_pixel(rig.transform.position, rig.camera, rig.viewport);
    Vector2 center = screen_point(&rig, rig.transform.position);
    Vector2 start = screen_point(&rig, (Vector3){ s*0.7f, s*0.7f, 0.0f });
    Vector2 end = { center.x + (start.x - center.x)*2.0f, center.y + (start.y - center.y)*2.0f };
    rg_begin_drag(&rig.ctx, rig.transform, rig.transform.position, rig.camera, rig.viewport, start, RG_HANDLE_XY, axes, RG_MODE_SCALE);
    rg_apply_drag(&rig.ctx, &rig.transform, rig.camera, rig.viewport, end);
    CHECK_NEAR(rig.transform.scale.x, 2.0f, 0.05f);
    CHECK_NEAR(rig.transform.scale.y, 2.0f, 0.05f);
    CHECK_NEAR(rig.transform.scale.z, 1.0f, 0.05f);
    CHECK_NEAR(rig.ctx.dragValue, 2.0f, 0.05f);
}

static void absolute_snap(void)
{
    Rig rig = rig_new(RG_MODE_TRANSLATE);
    rig.ctx.snapping = true;
    rig.ctx.snapAbsolute = true;
    rig.ctx.snapTranslate = 1.0f;
    rig.transform.position = (Vector3){ 1.2f, 0.0f, 0.0f };
    Vector3 pivot = rig.transform.position;
    Vector3 axes[3];
    rg_axes(rig.transform, rig.ctx.space, axes);
    Vector2 start = screen_point(&rig, Vector3Add(pivot, (Vector3){ 1.0f, 0.0f, 0.0f }));
    Vector2 end = screen_point(&rig, Vector3Add(pivot, (Vector3){ 1.4f, 0.0f, 0.0f }));
    rg_begin_drag(&rig.ctx, rig.transform, pivot, rig.camera, rig.viewport, start, RG_HANDLE_X, axes, RG_MODE_TRANSLATE);
    rg_apply_drag(&rig.ctx, &rig.transform, rig.camera, rig.viewport, end);
    CHECK_NEAR(rig.transform.position.x, 2.0f, 0.03f);
}

static void draw_into_texture(void)
{
    RenderTexture2D target = LoadRenderTexture(320, 240);
    CHECK(IsRenderTextureValid(target));
    Rectangle viewport = { 0.0f, 0.0f, 320.0f, 240.0f };
    Vector2 surface = { 320.0f, 240.0f };
    Rig rig = rig_new(RG_MODE_ALL);
    rig.transform.position = (Vector3){ 0.0f, 1.0f, 0.0f };

    BeginTextureMode(target);
    ClearBackground(BLANK);
    BeginMode3D(rig.camera);
    RgDrawEx(&rig.ctx, rig.transform, rig.camera, viewport, surface);
    RgDrawBoundsEx((BoundingBox){ { -0.5f, 0.5f, -0.5f }, { 0.5f, 1.5f, 0.5f } },
                   rig.camera, viewport, surface, WHITE);
    EndMode3D();
    EndTextureMode();

    UnloadRenderTexture(target);
}

int main(void)
{
    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(800, 600, "raygizmo drag tests");
    SetTargetFPS(60);

    BeginMode3D(rig_new(RG_MODE_TRANSLATE).camera);

    drag_translate_axis();
    drag_translate_snap();
    drag_translate_plane();
    drag_rotate_z();
    drag_scale_axis();
    drag_scale_uniform();
    drag_rotate_snap();
    pick_handles();
    input_translate_x();
    axis_constraints();
    pivot_rotation();
    scale_plane_drag();
    absolute_snap();

    EndMode3D();

    draw_into_texture();

    CloseWindow();

    if (failures == 0) {
        printf("raygizmo drag: all tests passed\n");
        return 0;
    }
    printf("raygizmo drag: %d test(s) failed\n", failures);
    return 1;
}
