// raygizmo - transform gizmos for raylib, single header
// https://github.com/gabriel-aplok/raygizmo
//
// #define RAYGIZMO_IMPLEMENTATION in one translation unit before including this file.

#ifndef RAYGIZMO_H
#define RAYGIZMO_H

#include "raylib.h"
#include "raymath.h"

#define RAYGIZMO_VERSION_MAJOR 0
#define RAYGIZMO_VERSION_MINOR 1
#define RAYGIZMO_VERSION_PATCH 0

#ifdef __cplusplus
extern "C" {
#endif

typedef enum RgMode {
    RG_MODE_NONE = 0,
    RG_MODE_TRANSLATE = 1 << 0,
    RG_MODE_ROTATE = 1 << 1,
    RG_MODE_SCALE = 1 << 2,
    RG_MODE_ALL = RG_MODE_TRANSLATE | RG_MODE_ROTATE | RG_MODE_SCALE
} RgMode;

typedef enum RgSpace {
    RG_SPACE_WORLD = 0,
    RG_SPACE_LOCAL
} RgSpace;

typedef enum RgAxis {
    RG_AXIS_NONE = 0,
    RG_AXIS_X = 1 << 0,
    RG_AXIS_Y = 1 << 1,
    RG_AXIS_Z = 1 << 2,
    RG_AXIS_ALL = RG_AXIS_X | RG_AXIS_Y | RG_AXIS_Z
} RgAxis;

typedef enum RgPivot {
    RG_PIVOT_ORIGIN = 0,
    RG_PIVOT_CENTER,
    RG_PIVOT_WORLD
} RgPivot;

typedef enum RgHandle {
    RG_HANDLE_NONE = 0,
    RG_HANDLE_X,
    RG_HANDLE_Y,
    RG_HANDLE_Z,
    RG_HANDLE_XY,
    RG_HANDLE_YZ,
    RG_HANDLE_ZX,
    RG_HANDLE_SCREEN,
    RG_HANDLE_UNIFORM
} RgHandle;

typedef struct RgTransform {
    Vector3 position;
    Quaternion rotation;
    Vector3 scale;
} RgTransform;

typedef struct RgInput {
    Vector2 mouse;
    bool mouseDown;
    bool mousePressed;
    bool mouseReleased;
    bool snapModifier;
} RgInput;

typedef struct RgStyle {
    Color axisColor[3];
    Color activeColor;
    Color hoverColor;
    Color screenColor;
    Color uniformColor;
    float axisLength;      // gizmo arm length in pixels
    float axisThickness;   // line width in pixels
    float pickRadius;      // pointer pick tolerance in pixels
    float centerRadius;    // screen handle radius in pixels
    float handleSize;      // scale handle side in pixels
    float labelSize;       // axis label font size in pixels
    bool showLabels;
} RgStyle;

typedef struct RgContext {
    RgMode mode;
    RgSpace space;
    RgPivot pivot;
    Vector3 pivotPoint;
    RgAxis axisMask;
    bool snapping;
    bool snapAbsolute;
    float snapTranslate;
    float snapRotate;      // degrees
    float snapScale;
    bool enabled;
    RgStyle style;

    // read-only state after RgUpdate
    RgHandle hovered;
    RgMode hoveredMode;
    RgHandle active;
    RgMode activeMode;
    bool changed;
    bool dragBegan;
    bool dragEnded;
    bool snappingActive;
    Vector3 deltaPosition;
    Quaternion deltaRotation;
    Vector3 deltaScale;
    float dragValue;
    bool dragValueValid;

    RgTransform dragStart;
    Vector3 dragAxis;
    Vector3 dragPlaneNormal;
    Vector3 dragPlaneU;
    Vector3 dragPlaneV;
    Vector3 dragHit;
    float dragParam;
    float dragAngle;
    float dragDistance;
    int dragIndex;
    bool dragScreenAngle;
    Vector3 dragPivot;
} RgContext;

RgStyle RgStyleDefault(void);
RgContext RgContextDefault(void);
RgTransform RgTransformIdentity(void);
RgInput RgInputDefault(void);
RgTransform RgTransformFromMatrix(Matrix m);
Matrix RgTransformToMatrix(RgTransform t);

// reads raylib mouse and ctrl key
bool RgUpdate(RgContext *ctx, RgTransform *transform, Camera3D camera, Rectangle viewport);
// uses injected input, for editors and other engines
bool RgUpdateInput(RgContext *ctx, RgTransform *transform, Camera3D camera, Rectangle viewport, RgInput input);
// draws the gizmo inside BeginMode3D
void RgDraw(const RgContext *ctx, RgTransform transform, Camera3D camera, Rectangle viewport);
// draws with an explicit render surface size, for render textures and panels
void RgDrawEx(const RgContext *ctx, RgTransform transform, Camera3D camera, Rectangle viewport, Vector2 surfaceSize);
// convenience: update then draw
bool RgManipulate(RgContext *ctx, RgTransform *transform, Camera3D camera, Rectangle viewport);
bool RgManipulateEx(RgContext *ctx, RgTransform *transform, Camera3D camera, Rectangle viewport, Vector2 surfaceSize);

bool RgIsDragging(const RgContext *ctx);
bool RgIsHovering(const RgContext *ctx);

// screen-space wire box
void RgDrawBounds(BoundingBox bounds, Camera3D camera, Rectangle viewport, Color color);
void RgDrawBoundsEx(BoundingBox bounds, Camera3D camera, Rectangle viewport, Vector2 surfaceSize, Color color);

// distance-faded XZ grid
void RgDrawGrid(int halfLines, float spacing, Color color);
void RgDrawGridEx(Vector3 center, int halfLines, float spacing, float fadeDistance, Color color);
void RgDrawInfiniteGrid(Camera3D camera, float spacing, float fadeDistance, Color color);

#ifdef __cplusplus
}
#endif

#endif // RAYGIZMO_H

#ifdef RAYGIZMO_IMPLEMENTATION

#include "rlgl.h"
#include <math.h>
#include <stddef.h>
#include <string.h>

#ifndef RG_PI
    #define RG_PI 3.14159265358979323846f
#endif

#define RG_DEFAULT_AXIS_LENGTH 110.0f
#define RG_DEFAULT_AXIS_THICKNESS 3.0f
#define RG_DEFAULT_PICK_RADIUS 8.0f
#define RG_DEFAULT_CENTER_RADIUS 11.0f
#define RG_DEFAULT_HANDLE_SIZE 10.0f
#define RG_PLANE_OFFSET 0.36f
#define RG_PLANE_SIZE 0.26f
#define RG_SCALE_PLANE_OFFSET 0.64f
#define RG_SCALE_PLANE_SIZE 0.18f
#define RG_PLANE_MIN_AREA 24.0f
#define RG_PLANE_PICK_DOT 0.15f
#define RG_PLANE_FILL_ALPHA 105
#define RG_PLANE_FILL_ALPHA_HOVER 160
#define RG_PLANE_FILL_ALPHA_ACTIVE 205
#define RG_SCALE_PLANE_FILL_ALPHA 70
#define RG_SCALE_PLANE_FILL_ALPHA_HOVER 115
#define RG_SCALE_PLANE_FILL_ALPHA_ACTIVE 160
#define RG_AXIS_TIP_RATIO 0.92f
#define RG_SCREEN_RING_RATIO 1.18f
#define RG_SCREEN_RING_WIDTH 0.60f
#define RG_SCREEN_RING_ALPHA 195
#define RG_RING_WIDTH 1.12f
#define RG_RING_BACK_WIDTH 0.85f
#define RG_RING_BACK_ALPHA 0.36f
#define RG_HOVER_BOOST 1.15f
#define RG_ROTATE_HOVER_BOOST 1.20f
#define RG_CENTER_HANDLE_RATIO 0.45f
#define RG_UNIFORM_HANDLE_RATIO 0.62f
#define RG_SCALE_LINE_END_RATIO 0.70f
#define RG_ROTATE_CENTER_RADIUS 2.0f
#define RG_RING_SEGMENTS 72
#define RG_EPSILON 1e-6f
#define RG_SMALL 1e-4f


RgStyle RgStyleDefault(void)
{
    RgStyle s;
    memset(&s, 0, sizeof(s));
    s.axisColor[0] = (Color){ 235, 82, 82, 255 };
    s.axisColor[1] = (Color){ 92, 214, 108, 255 };
    s.axisColor[2] = (Color){ 84, 142, 255, 255 };
    s.activeColor = (Color){ 255, 214, 92, 255 };
    s.hoverColor = (Color){ 255, 236, 150, 255 };
    s.screenColor = (Color){ 222, 224, 230, 255 };
    s.uniformColor = (Color){ 222, 224, 230, 255 };
    s.axisLength = RG_DEFAULT_AXIS_LENGTH;
    s.axisThickness = RG_DEFAULT_AXIS_THICKNESS;
    s.pickRadius = RG_DEFAULT_PICK_RADIUS;
    s.centerRadius = RG_DEFAULT_CENTER_RADIUS;
    s.handleSize = RG_DEFAULT_HANDLE_SIZE;
    s.labelSize = 14.0f;
    s.showLabels = false;
    return s;
}

RgContext RgContextDefault(void)
{
    RgContext c;
    memset(&c, 0, sizeof(c));
    c.mode = RG_MODE_TRANSLATE;
    c.space = RG_SPACE_WORLD;
    c.pivot = RG_PIVOT_ORIGIN;
    c.pivotPoint = (Vector3){ 0.0f, 0.0f, 0.0f };
    c.axisMask = RG_AXIS_ALL;
    c.snapping = false;
    c.snapAbsolute = false;
    c.snapTranslate = 0.5f;
    c.snapRotate = 15.0f;
    c.snapScale = 0.1f;
    c.enabled = true;
    c.style = RgStyleDefault();
    return c;
}

RgInput RgInputDefault(void)
{
    RgInput input;
    memset(&input, 0, sizeof(input));
    return input;
}

RgTransform RgTransformIdentity(void)
{
    RgTransform t;
    memset(&t, 0, sizeof(t));
    t.position = (Vector3){ 0.0f, 0.0f, 0.0f };
    t.rotation = QuaternionIdentity();
    t.scale = (Vector3){ 1.0f, 1.0f, 1.0f };
    return t;
}

RgTransform RgTransformFromMatrix(Matrix m)
{
    RgTransform t = RgTransformIdentity();
    MatrixDecompose(m, &t.position, &t.rotation, &t.scale);
    return t;
}

Matrix RgTransformToMatrix(RgTransform t)
{
#if (RAYLIB_VERSION_MAJOR > 6) || (RAYLIB_VERSION_MAJOR == 6 && RAYLIB_VERSION_MINOR >= 2)
    Matrix m = MatrixMultiply(MatrixScale(t.scale.x, t.scale.y, t.scale.z), QuaternionToMatrix(t.rotation));
    return MatrixMultiply(m, MatrixTranslate(t.position.x, t.position.y, t.position.z));
#else
    // raylib 6.1 and older decompose rows, keep translation in the last column
    Matrix m = MatrixMultiply(QuaternionToMatrix(t.rotation), MatrixScale(t.scale.x, t.scale.y, t.scale.z));
    m.m12 = t.position.x;
    m.m13 = t.position.y;
    m.m14 = t.position.z;
    return m;
#endif
}

bool RgIsDragging(const RgContext *ctx)
{
    return ctx != NULL && ctx->active != RG_HANDLE_NONE;
}

bool RgIsHovering(const RgContext *ctx)
{
    return ctx != NULL && ctx->hovered != RG_HANDLE_NONE;
}


static float rg_clampf(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static float rg_snapf(float v, float step)
{
    if (step <= 0.0f) return v;
    return roundf(v/step)*step;
}

static bool rg_vec_equal(Vector3 a, Vector3 b)
{
    return fabsf(a.x - b.x) < RG_SMALL && fabsf(a.y - b.y) < RG_SMALL && fabsf(a.z - b.z) < RG_SMALL;
}

static bool rg_transform_equal(RgTransform a, RgTransform b)
{
    if (!rg_vec_equal(a.position, b.position)) return false;
    if (!rg_vec_equal(a.scale, b.scale)) return false;
    Quaternion p = a.rotation;
    Quaternion q = b.rotation;
    float d = fabsf(p.x*q.x + p.y*q.y + p.z*q.z + p.w*q.w);
    return d > 1.0f - RG_SMALL;
}

static Vector2 rg_world_to_screen(Vector3 p, Camera3D cam, Rectangle vp)
{
    Vector2 s = GetWorldToScreenEx(p, cam, (int)vp.width, (int)vp.height);
    return (Vector2){ s.x + vp.x, s.y + vp.y };
}

static Ray rg_screen_ray(Vector2 mouse, Camera3D cam, Rectangle vp)
{
    return GetScreenToWorldRayEx((Vector2){ mouse.x - vp.x, mouse.y - vp.y }, cam, (int)vp.width, (int)vp.height);
}

static void rg_camera_basis(Camera3D cam, Vector3 *right, Vector3 *up)
{
    Vector3 fwd = Vector3Subtract(cam.target, cam.position);
    if (Vector3LengthSqr(fwd) < RG_EPSILON) fwd = (Vector3){ 0.0f, 0.0f, -1.0f };
    fwd = Vector3Normalize(fwd);
    Vector3 r = Vector3CrossProduct(fwd, cam.up);
    if (Vector3LengthSqr(r) < RG_EPSILON) r = (Vector3){ 1.0f, 0.0f, 0.0f };
    r = Vector3Normalize(r);
    *right = r;
    *up = Vector3Normalize(Vector3CrossProduct(r, fwd));
}

static float rg_world_per_pixel(Vector3 origin, Camera3D cam, Rectangle vp)
{
    Vector3 right = { 1.0f, 0.0f, 0.0f };
    Vector3 up = { 0.0f, 1.0f, 0.0f };
    rg_camera_basis(cam, &right, &up);
    Vector2 a = rg_world_to_screen(origin, cam, vp);
    Vector2 b = rg_world_to_screen(Vector3Add(origin, right), cam, vp);
    float px = Vector2Distance(a, b);
    if (px <= RG_SMALL) return 1.0f;
    return 1.0f/px;
}

static Vector3 rg_axis_dir(RgTransform t, RgSpace space, int axis)
{
    Vector3 v = (axis == 0) ? (Vector3){ 1.0f, 0.0f, 0.0f }
             : (axis == 1) ? (Vector3){ 0.0f, 1.0f, 0.0f }
             :               (Vector3){ 0.0f, 0.0f, 1.0f };
    if (space == RG_SPACE_LOCAL) v = Vector3RotateByQuaternion(v, t.rotation);
    return Vector3Normalize(v);
}

static bool rg_mode_has(RgMode mask, RgMode mode)
{
    return (mask & mode) != 0;
}

static bool rg_center_conflict(RgMode mask)
{
    return rg_mode_has(mask, RG_MODE_TRANSLATE) && rg_mode_has(mask, RG_MODE_SCALE);
}

static bool rg_axis_on(const RgContext *ctx, int axis)
{
    return (ctx->axisMask & (1 << axis)) != 0;
}

static bool rg_plane_on(const RgContext *ctx, int normalAxis)
{
    return rg_axis_on(ctx, (normalAxis + 1)%3) && rg_axis_on(ctx, (normalAxis + 2)%3);
}

static bool rg_handle_on(const RgContext *ctx, RgHandle handle)
{
    if (handle >= RG_HANDLE_X && handle <= RG_HANDLE_Z) return rg_axis_on(ctx, (int)handle - (int)RG_HANDLE_X);
    if (handle == RG_HANDLE_XY) return rg_plane_on(ctx, 2);
    if (handle == RG_HANDLE_YZ) return rg_plane_on(ctx, 0);
    if (handle == RG_HANDLE_ZX) return rg_plane_on(ctx, 1);
    return true;
}

static Vector3 rg_pivot_position(const RgContext *ctx, RgTransform t)
{
    if (ctx->pivot == RG_PIVOT_WORLD) return (Vector3){ 0.0f, 0.0f, 0.0f };
    if (ctx->pivot == RG_PIVOT_CENTER) return ctx->pivotPoint;
    return t.position;
}

static void rg_axes(RgTransform t, RgSpace space, Vector3 axes[3])
{
    axes[0] = rg_axis_dir(t, space, 0);
    axes[1] = rg_axis_dir(t, space, 1);
    axes[2] = rg_axis_dir(t, space, 2);
}

static bool rg_ray_plane(Ray ray, Vector3 point, Vector3 normal, Vector3 *out)
{
    float den = Vector3DotProduct(ray.direction, normal);
    if (fabsf(den) < RG_SMALL) return false;
    float t = Vector3DotProduct(Vector3Subtract(point, ray.position), normal)/den;
    if (t <= 0.0f) return false;
    *out = Vector3Add(ray.position, Vector3Scale(ray.direction, t));
    return true;
}

static bool rg_ray_line_param(Ray ray, Vector3 origin, Vector3 dir, float *out)
{
    Vector3 w0 = Vector3Subtract(origin, ray.position);
    float a = Vector3DotProduct(dir, dir);
    float b = Vector3DotProduct(dir, ray.direction);
    float c = Vector3DotProduct(ray.direction, ray.direction);
    float d = Vector3DotProduct(dir, w0);
    float e = Vector3DotProduct(ray.direction, w0);
    float den = a*c - b*b;
    if (fabsf(den) < RG_EPSILON) return false;
    *out = (b*e - c*d)/den;
    return true;
}

static void rg_plane_basis(Vector3 normal, Vector3 *u, Vector3 *v)
{
    Vector3 ref = (fabsf(normal.y) < 0.9f) ? (Vector3){ 0.0f, 1.0f, 0.0f } : (Vector3){ 1.0f, 0.0f, 0.0f };
    *u = Vector3Normalize(Vector3CrossProduct(ref, normal));
    *v = Vector3Normalize(Vector3CrossProduct(normal, *u));
}

static float rg_plane_angle(Vector3 point, Vector3 center, Vector3 u, Vector3 v)
{
    Vector3 d = Vector3Subtract(point, center);
    return atan2f(Vector3DotProduct(d, v), Vector3DotProduct(d, u));
}

static float rg_wrap_angle(float a)
{
    while (a > RG_PI) a -= 2.0f*RG_PI;
    while (a < -RG_PI) a += 2.0f*RG_PI;
    return a;
}


typedef struct RgPick {
    float score;
    RgHandle handle;
    RgMode mode;
} RgPick;

static void rg_pick_try(RgPick *best, RgMode mode, float score, bool ok, RgHandle handle)
{
    if (ok && score < best->score) {
        best->score = score;
        best->handle = handle;
        best->mode = mode;
    }
}

static float rg_point_segment_distance(Vector2 p, Vector2 a, Vector2 b)
{
    Vector2 ab = Vector2Subtract(b, a);
    float len2 = Vector2DotProduct(ab, ab);
    if (len2 < RG_EPSILON) return Vector2Distance(p, a);
    float t = rg_clampf(Vector2DotProduct(Vector2Subtract(p, a), ab)/len2, 0.0f, 1.0f);
    Vector2 q = Vector2Add(a, Vector2Scale(ab, t));
    return Vector2Distance(p, q);
}

static bool rg_point_in_quad(Vector2 p, Vector2 q[4])
{
    int positive = 0;
    int negative = 0;
    for (int i = 0; i < 4; i++) {
        Vector2 a = q[i];
        Vector2 b = q[(i + 1)%4];
        float cross = (b.x - a.x)*(p.y - a.y) - (b.y - a.y)*(p.x - a.x);
        if (cross > 0.0f) positive++;
        if (cross < 0.0f) negative++;
    }
    return positive == 0 || negative == 0;
}

static float rg_polyline_distance(Vector2 p, int segments, Vector3 center, Vector3 u, Vector3 v, float radius, Camera3D cam, Rectangle vp)
{
    float best = 1e30f;
    Vector2 a = rg_world_to_screen(Vector3Add(center, Vector3Scale(u, radius)), cam, vp);
    for (int i = 1; i <= segments; i++) {
        float t = (2.0f*RG_PI*(float)i)/(float)segments;
        Vector3 wp = Vector3Add(center, Vector3Add(Vector3Scale(u, cosf(t)*radius), Vector3Scale(v, sinf(t)*radius)));
        Vector2 b = rg_world_to_screen(wp, cam, vp);
        float d = rg_point_segment_distance(p, a, b);
        if (d < best) best = d;
        a = b;
    }
    return best;
}

static void rg_pick_mode(const RgContext *ctx, RgMode mode, Vector3 pivot, Camera3D cam, Rectangle vp,
                         Vector2 mouse, float s, Vector3 axes[3], RgPick *best)
{
    Vector2 center = rg_world_to_screen(pivot, cam, vp);
    float pick = ctx->style.pickRadius;
    float centerRadius = ctx->style.centerRadius;
    static const int planeA[3] = { 0, 1, 2 };
    static const int planeB[3] = { 1, 2, 0 };
    static const RgHandle planeHandle[3] = { RG_HANDLE_XY, RG_HANDLE_YZ, RG_HANDLE_ZX };

    if (mode == RG_MODE_TRANSLATE) {
        for (int i = 0; i < 3; i++) {
            int normalAxis = (i + 2)%3;
            if (!rg_plane_on(ctx, normalAxis)) continue;
            Vector3 normal = axes[normalAxis];
            Vector3 toEye = Vector3Normalize(Vector3Subtract(cam.position, pivot));
            if (fabsf(Vector3DotProduct(normal, toEye)) < RG_PLANE_PICK_DOT) continue;
            Vector3 a = axes[planeA[i]];
            Vector3 b = axes[planeB[i]];
            float off = RG_PLANE_OFFSET*s;
            float size = RG_PLANE_SIZE*s;
            Vector2 q[4];
            q[0] = rg_world_to_screen(Vector3Add(pivot, Vector3Add(Vector3Scale(a, off), Vector3Scale(b, off))), cam, vp);
            q[1] = rg_world_to_screen(Vector3Add(pivot, Vector3Add(Vector3Scale(a, off), Vector3Scale(b, off + size))), cam, vp);
            q[2] = rg_world_to_screen(Vector3Add(pivot, Vector3Add(Vector3Scale(a, off + size), Vector3Scale(b, off + size))), cam, vp);
            q[3] = rg_world_to_screen(Vector3Add(pivot, Vector3Add(Vector3Scale(a, off + size), Vector3Scale(b, off))), cam, vp);
            if (rg_point_in_quad(mouse, q)) rg_pick_try(best, mode, 0.0f, true, planeHandle[i]);
        }

        if (!rg_center_conflict(ctx->mode)) {
            float dist = Vector2Distance(mouse, center);
            rg_pick_try(best, mode, dist - centerRadius, dist <= centerRadius, RG_HANDLE_SCREEN);
        }

        for (int i = 0; i < 3; i++) {
            if (!rg_axis_on(ctx, i)) continue;
            Vector2 b = rg_world_to_screen(Vector3Add(pivot, Vector3Scale(axes[i], s*RG_AXIS_TIP_RATIO)), cam, vp);
            float d = rg_point_segment_distance(mouse, center, b);
            rg_pick_try(best, mode, d, d <= pick, (RgHandle)(RG_HANDLE_X + i));
        }
    } else if (mode == RG_MODE_ROTATE) {
        for (int i = 0; i < 3; i++) {
            if (!rg_axis_on(ctx, i)) continue;
            Vector3 u = axes[(i + 1)%3];
            Vector3 v = axes[(i + 2)%3];
            float d = rg_polyline_distance(mouse, RG_RING_SEGMENTS, pivot, u, v, s, cam, vp);
            rg_pick_try(best, mode, d, d <= pick, (RgHandle)(RG_HANDLE_X + i));
        }
        Vector3 right = { 1.0f, 0.0f, 0.0f };
        Vector3 up = { 0.0f, 1.0f, 0.0f };
        rg_camera_basis(cam, &right, &up);
        float d = rg_polyline_distance(mouse, RG_RING_SEGMENTS, pivot, right, up, s*RG_SCREEN_RING_RATIO, cam, vp);
        rg_pick_try(best, mode, d, d <= pick, RG_HANDLE_SCREEN);
    } else if (mode == RG_MODE_SCALE) {
        if (!rg_center_conflict(ctx->mode)) {
            float dist = Vector2Distance(mouse, center);
            rg_pick_try(best, mode, dist - centerRadius, dist <= centerRadius, RG_HANDLE_UNIFORM);
        }

        for (int i = 0; i < 3; i++) {
            int normalAxis = (i + 2)%3;
            if (!rg_plane_on(ctx, normalAxis)) continue;
            Vector3 normal = axes[normalAxis];
            Vector3 toEye = Vector3Normalize(Vector3Subtract(cam.position, pivot));
            if (fabsf(Vector3DotProduct(normal, toEye)) < RG_PLANE_PICK_DOT) continue;
            Vector3 a = axes[planeA[i]];
            Vector3 b = axes[planeB[i]];
            float off = RG_SCALE_PLANE_OFFSET*s;
            float size = RG_SCALE_PLANE_SIZE*s;
            Vector2 q[4];
            q[0] = rg_world_to_screen(Vector3Add(pivot, Vector3Add(Vector3Scale(a, off), Vector3Scale(b, off))), cam, vp);
            q[1] = rg_world_to_screen(Vector3Add(pivot, Vector3Add(Vector3Scale(a, off), Vector3Scale(b, off + size))), cam, vp);
            q[2] = rg_world_to_screen(Vector3Add(pivot, Vector3Add(Vector3Scale(a, off + size), Vector3Scale(b, off + size))), cam, vp);
            q[3] = rg_world_to_screen(Vector3Add(pivot, Vector3Add(Vector3Scale(a, off + size), Vector3Scale(b, off))), cam, vp);
            if (rg_point_in_quad(mouse, q)) rg_pick_try(best, mode, 0.0f, true, planeHandle[i]);
        }

        for (int i = 0; i < 3; i++) {
            if (!rg_axis_on(ctx, i)) continue;
            Vector2 b = rg_world_to_screen(Vector3Add(pivot, Vector3Scale(axes[i], s*RG_AXIS_TIP_RATIO)), cam, vp);
            float d = rg_point_segment_distance(mouse, center, b);
            rg_pick_try(best, mode, d, d <= pick, (RgHandle)(RG_HANDLE_X + i));
        }
    }
}

static RgHandle rg_pick(RgContext *ctx, RgTransform t, Camera3D cam, Rectangle vp, Vector2 mouse, float s,
                        Vector3 axes[3], RgMode *outMode)
{
    *outMode = RG_MODE_NONE;
    Vector3 pivot = rg_pivot_position(ctx, t);
    Vector2 center = rg_world_to_screen(pivot, cam, vp);
    if (Vector2Distance(mouse, center) > ctx->style.axisLength*1.25f + ctx->style.pickRadius) return RG_HANDLE_NONE;

    RgPick best = { 1e30f, RG_HANDLE_NONE, RG_MODE_NONE };
    static const RgMode modes[3] = { RG_MODE_TRANSLATE, RG_MODE_ROTATE, RG_MODE_SCALE };
    for (int i = 0; i < 3; i++) {
        if (rg_mode_has(ctx->mode, modes[i])) {
            rg_pick_mode(ctx, modes[i], pivot, cam, vp, mouse, s, axes, &best);
        }
    }
    *outMode = best.mode;
    return best.handle;
}

static void rg_begin_drag(RgContext *ctx, RgTransform t, Vector3 pivot, Camera3D cam, Rectangle vp, Vector2 mouse,
                          RgHandle handle, Vector3 axes[3], RgMode mode)
{
    ctx->active = handle;
    ctx->activeMode = mode;
    ctx->hovered = handle;
    ctx->hoveredMode = mode;
    ctx->changed = false;
    ctx->dragStart = t;
    ctx->dragPivot = pivot;
    ctx->dragIndex = -1;
    ctx->dragScreenAngle = false;
    ctx->dragValue = 0.0f;
    ctx->dragValueValid = false;

    Ray ray = rg_screen_ray(mouse, cam, vp);
    Vector3 hit = pivot;

    if (handle >= RG_HANDLE_X && handle <= RG_HANDLE_Z) {
        int i = (int)handle - (int)RG_HANDLE_X;
        ctx->dragIndex = i;
        ctx->dragAxis = axes[i];
        if (ctx->activeMode == RG_MODE_ROTATE) {
            ctx->dragPlaneNormal = axes[i];
            rg_plane_basis(ctx->dragPlaneNormal, &ctx->dragPlaneU, &ctx->dragPlaneV);
            if (rg_ray_plane(ray, pivot, ctx->dragPlaneNormal, &hit)) {
                ctx->dragHit = hit;
                ctx->dragAngle = rg_plane_angle(hit, pivot, ctx->dragPlaneU, ctx->dragPlaneV);
            } else {
                ctx->dragScreenAngle = true;
                Vector2 c = rg_world_to_screen(pivot, cam, vp);
                ctx->dragAngle = atan2f(mouse.y - c.y, mouse.x - c.x);
            }
        } else {
            rg_ray_line_param(ray, pivot, ctx->dragAxis, &ctx->dragParam);
        }
        return;
    }

    if (handle == RG_HANDLE_XY || handle == RG_HANDLE_YZ || handle == RG_HANDLE_ZX) {
        int i = (handle == RG_HANDLE_XY) ? 2 : (handle == RG_HANDLE_YZ) ? 0 : 1;
        ctx->dragIndex = i;
        ctx->dragPlaneNormal = axes[i];
        ctx->dragPlaneU = axes[(i + 1)%3];
        ctx->dragPlaneV = axes[(i + 2)%3];
        ctx->dragAxis = axes[i];
        if (rg_ray_plane(ray, pivot, ctx->dragPlaneNormal, &hit)) ctx->dragHit = hit;
        else ctx->dragHit = pivot;
        if (ctx->activeMode == RG_MODE_SCALE) {
            Vector2 c = rg_world_to_screen(pivot, cam, vp);
            ctx->dragDistance = Vector2Distance(mouse, c);
        }
        return;
    }

    if (handle == RG_HANDLE_SCREEN) {
        Vector3 right = { 1.0f, 0.0f, 0.0f };
        Vector3 up = { 0.0f, 1.0f, 0.0f };
        rg_camera_basis(cam, &right, &up);
        Vector3 view = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
        if (ctx->activeMode == RG_MODE_ROTATE) {
            ctx->dragAxis = view;
            ctx->dragPlaneNormal = view;
            rg_plane_basis(ctx->dragPlaneNormal, &ctx->dragPlaneU, &ctx->dragPlaneV);
            if (rg_ray_plane(ray, pivot, ctx->dragPlaneNormal, &hit)) {
                ctx->dragHit = hit;
                ctx->dragAngle = rg_plane_angle(hit, pivot, ctx->dragPlaneU, ctx->dragPlaneV);
            } else {
                ctx->dragScreenAngle = true;
                Vector2 c = rg_world_to_screen(pivot, cam, vp);
                ctx->dragAngle = atan2f(mouse.y - c.y, mouse.x - c.x);
            }
        } else {
            ctx->dragPlaneNormal = view;
            ctx->dragPlaneU = right;
            ctx->dragPlaneV = up;
            if (rg_ray_plane(ray, pivot, ctx->dragPlaneNormal, &hit)) ctx->dragHit = hit;
            else ctx->dragHit = pivot;
        }
        return;
    }

    if (handle == RG_HANDLE_UNIFORM) {
        Vector2 c = rg_world_to_screen(pivot, cam, vp);
        ctx->dragDistance = Vector2Distance(mouse, c);
        return;
    }
}

static float rg_screen_angle(Camera3D cam, Rectangle vp, Vector3 center, Vector2 mouse)
{
    Vector2 c = rg_world_to_screen(center, cam, vp);
    return atan2f(mouse.y - c.y, mouse.x - c.x);
}

static Vector3 rg_axis_factor(int axis, float factor)
{
    return (Vector3){
        (axis == 0) ? factor : 1.0f,
        (axis == 1) ? factor : 1.0f,
        (axis == 2) ? factor : 1.0f
    };
}

static void rg_scale_position(RgTransform *t, RgTransform start, Vector3 pivot, Vector3 factor)
{
    Quaternion inv = QuaternionInvert(start.rotation);
    Vector3 local = Vector3RotateByQuaternion(Vector3Subtract(start.position, pivot), inv);
    local.x *= factor.x;
    local.y *= factor.y;
    local.z *= factor.z;
    Vector3 world = Vector3RotateByQuaternion(local, start.rotation);
    t->position = Vector3Add(pivot, world);
}

static void rg_apply_drag(RgContext *ctx, RgTransform *t, Camera3D cam, Rectangle vp, Vector2 mouse)
{
    Ray ray = rg_screen_ray(mouse, cam, vp);
    RgTransform st = ctx->dragStart;
    Vector3 pivot = ctx->dragPivot;
    bool snap = ctx->snappingActive || ctx->snapping;

    ctx->dragValueValid = false;

    if (ctx->activeMode == RG_MODE_TRANSLATE) {
        if (ctx->active >= RG_HANDLE_X && ctx->active <= RG_HANDLE_Z) {
            float param;
            if (rg_ray_line_param(ray, pivot, ctx->dragAxis, &param)) {
                float delta = param - ctx->dragParam;
                Vector3 pos = Vector3Add(st.position, Vector3Scale(ctx->dragAxis, delta));
                if (snap) {
                    if (ctx->snapAbsolute && ctx->space == RG_SPACE_WORLD) {
                        pos.x = rg_snapf(pos.x, ctx->snapTranslate);
                        pos.y = rg_snapf(pos.y, ctx->snapTranslate);
                        pos.z = rg_snapf(pos.z, ctx->snapTranslate);
                    } else {
                        delta = rg_snapf(delta, ctx->snapTranslate);
                        pos = Vector3Add(st.position, Vector3Scale(ctx->dragAxis, delta));
                    }
                }
                t->position = pos;
                ctx->dragValue = delta;
                ctx->dragValueValid = true;
            }
        } else if (ctx->active == RG_HANDLE_XY || ctx->active == RG_HANDLE_YZ || ctx->active == RG_HANDLE_ZX) {
            Vector3 hit;
            if (rg_ray_plane(ray, pivot, ctx->dragPlaneNormal, &hit)) {
                Vector3 delta = Vector3Subtract(hit, ctx->dragHit);
                Vector3 pos = Vector3Add(st.position, delta);
                if (snap) {
                    if (ctx->snapAbsolute && ctx->space == RG_SPACE_WORLD) {
                        pos.x = rg_snapf(pos.x, ctx->snapTranslate);
                        pos.y = rg_snapf(pos.y, ctx->snapTranslate);
                        pos.z = rg_snapf(pos.z, ctx->snapTranslate);
                    } else {
                        float du = rg_snapf(Vector3DotProduct(delta, ctx->dragPlaneU), ctx->snapTranslate);
                        float dv = rg_snapf(Vector3DotProduct(delta, ctx->dragPlaneV), ctx->snapTranslate);
                        delta = Vector3Add(Vector3Scale(ctx->dragPlaneU, du), Vector3Scale(ctx->dragPlaneV, dv));
                        pos = Vector3Add(st.position, delta);
                    }
                }
                t->position = pos;
                ctx->dragValue = Vector3Length(delta);
                ctx->dragValueValid = true;
            }
        } else if (ctx->active == RG_HANDLE_SCREEN) {
            Vector3 hit;
            if (rg_ray_plane(ray, pivot, ctx->dragPlaneNormal, &hit)) {
                Vector3 delta = Vector3Subtract(hit, ctx->dragHit);
                Vector3 pos = Vector3Add(st.position, delta);
                if (snap) {
                    if (ctx->snapAbsolute && ctx->space == RG_SPACE_WORLD) {
                        pos.x = rg_snapf(pos.x, ctx->snapTranslate);
                        pos.y = rg_snapf(pos.y, ctx->snapTranslate);
                        pos.z = rg_snapf(pos.z, ctx->snapTranslate);
                    } else {
                        delta.x = rg_snapf(delta.x, ctx->snapTranslate);
                        delta.y = rg_snapf(delta.y, ctx->snapTranslate);
                        delta.z = rg_snapf(delta.z, ctx->snapTranslate);
                        pos = Vector3Add(st.position, delta);
                    }
                }
                t->position = pos;
                ctx->dragValue = Vector3Length(delta);
                ctx->dragValueValid = true;
            }
        }
    } else if (ctx->activeMode == RG_MODE_ROTATE) {
        float delta = 0.0f;
        bool haveAngle = false;
        if (!ctx->dragScreenAngle) {
            Vector3 hit;
            if (rg_ray_plane(ray, pivot, ctx->dragPlaneNormal, &hit)) {
                float angle = rg_plane_angle(hit, pivot, ctx->dragPlaneU, ctx->dragPlaneV);
                delta = rg_wrap_angle(angle - ctx->dragAngle);
                haveAngle = true;
            }
        }
        if (!haveAngle) {
            float angle = rg_screen_angle(cam, vp, pivot, mouse);
            delta = rg_wrap_angle(angle - ctx->dragAngle);
            float sign = Vector3DotProduct(ctx->dragAxis, Vector3Normalize(Vector3Subtract(cam.target, cam.position)));
            if (sign > 0.0f) delta = -delta;
        }
        if (snap) delta = rg_snapf(delta, ctx->snapRotate*DEG2RAD);

        Quaternion q;
        if (ctx->space == RG_SPACE_LOCAL && ctx->active >= RG_HANDLE_X && ctx->active <= RG_HANDLE_Z) {
            Vector3 local = (Vector3){ (ctx->dragIndex == 0) ? 1.0f : 0.0f,
                                       (ctx->dragIndex == 1) ? 1.0f : 0.0f,
                                       (ctx->dragIndex == 2) ? 1.0f : 0.0f };
            q = QuaternionMultiply(st.rotation, QuaternionFromAxisAngle(local, delta));
        } else {
            q = QuaternionMultiply(QuaternionFromAxisAngle(ctx->dragAxis, delta), st.rotation);
        }
        t->rotation = QuaternionNormalize(q);
        Quaternion worldDelta = QuaternionMultiply(t->rotation, QuaternionInvert(st.rotation));
        Vector3 offset = Vector3RotateByQuaternion(Vector3Subtract(st.position, pivot), worldDelta);
        t->position = Vector3Add(pivot, offset);
        ctx->dragValue = delta*RAD2DEG;
        ctx->dragValueValid = true;
    } else if (ctx->activeMode == RG_MODE_SCALE) {
        if (ctx->active == RG_HANDLE_UNIFORM) {
            Vector2 c = rg_world_to_screen(pivot, cam, vp);
            float dist = Vector2Distance(mouse, c);
            float factor = (ctx->dragDistance > 1.0f) ? dist/ctx->dragDistance : 1.0f;
            factor = fmaxf(factor, 0.01f);
            Vector3 sc = Vector3Scale(st.scale, factor);
            if (snap) {
                sc.x = fmaxf(rg_snapf(sc.x, ctx->snapScale), ctx->snapScale);
                sc.y = fmaxf(rg_snapf(sc.y, ctx->snapScale), ctx->snapScale);
                sc.z = fmaxf(rg_snapf(sc.z, ctx->snapScale), ctx->snapScale);
            }
            t->scale = sc;
            rg_scale_position(t, st, pivot, (Vector3){ factor, factor, factor });
            ctx->dragValue = factor;
            ctx->dragValueValid = true;
        } else if (ctx->active >= RG_HANDLE_X && ctx->active <= RG_HANDLE_Z) {
            float param;
            if (rg_ray_line_param(ray, pivot, ctx->dragAxis, &param) && fabsf(ctx->dragParam) > 1e-3f) {
                float factor = fmaxf(param/ctx->dragParam, 0.001f);
                int i = ctx->dragIndex;
                Vector3 sc = st.scale;
                float value = ((i == 0) ? st.scale.x : (i == 1) ? st.scale.y : st.scale.z)*factor;
                if (snap) value = rg_snapf(value, ctx->snapScale);
                value = fmaxf(value, 0.001f);
                if (i == 0) sc.x = value;
                else if (i == 1) sc.y = value;
                else sc.z = value;
                t->scale = sc;
                rg_scale_position(t, st, pivot, rg_axis_factor(i, factor));
                ctx->dragValue = factor;
                ctx->dragValueValid = true;
            }
        } else if (ctx->active == RG_HANDLE_XY || ctx->active == RG_HANDLE_YZ || ctx->active == RG_HANDLE_ZX) {
            Vector2 c = rg_world_to_screen(pivot, cam, vp);
            float dist = Vector2Distance(mouse, c);
            float factor = (ctx->dragDistance > 1.0f) ? dist/ctx->dragDistance : 1.0f;
            factor = fmaxf(factor, 0.01f);
            int i = ctx->dragIndex;
            int a = (i + 1)%3;
            int b = (i + 2)%3;
            Vector3 sc = st.scale;
            float va = ((a == 0) ? st.scale.x : (a == 1) ? st.scale.y : st.scale.z)*factor;
            float vb = ((b == 0) ? st.scale.x : (b == 1) ? st.scale.y : st.scale.z)*factor;
            if (snap) {
                va = rg_snapf(va, ctx->snapScale);
                vb = rg_snapf(vb, ctx->snapScale);
            }
            va = fmaxf(va, 0.001f);
            vb = fmaxf(vb, 0.001f);
            if (a == 0) sc.x = va; else if (a == 1) sc.y = va; else sc.z = va;
            if (b == 0) sc.x = vb; else if (b == 1) sc.y = vb; else sc.z = vb;
            t->scale = sc;
            Vector3 factor3 = (Vector3){ 1.0f, 1.0f, 1.0f };
            if (a == 0) factor3.x = factor; else if (a == 1) factor3.y = factor; else factor3.z = factor;
            if (b == 0) factor3.x = factor; else if (b == 1) factor3.y = factor; else factor3.z = factor;
            rg_scale_position(t, st, pivot, factor3);
            ctx->dragValue = factor;
            ctx->dragValueValid = true;
        }
    }
}

static void rg_update_deltas(RgContext *ctx, RgTransform t)
{
    ctx->deltaPosition = Vector3Subtract(t.position, ctx->dragStart.position);
    ctx->deltaRotation = QuaternionMultiply(t.rotation, QuaternionInvert(ctx->dragStart.rotation));
    ctx->deltaScale = Vector3Subtract(t.scale, ctx->dragStart.scale);
}

static Color rg_alpha(Color c, unsigned char a)
{
    c.a = a;
    return c;
}

static bool rg_is_active(const RgContext *ctx, RgMode mode, RgHandle handle)
{
    return ctx->active == handle && ctx->activeMode == mode;
}

static bool rg_is_hovered(const RgContext *ctx, RgMode mode, RgHandle handle)
{
    return ctx->hovered == handle && ctx->hoveredMode == mode;
}

static Color rg_axis_color(const RgContext *ctx, RgMode mode, RgHandle handle)
{
    int index = -1;
    if (handle >= RG_HANDLE_X && handle <= RG_HANDLE_Z) index = (int)handle - (int)RG_HANDLE_X;
    else if (handle == RG_HANDLE_XY) index = 2;
    else if (handle == RG_HANDLE_YZ) index = 0;
    else if (handle == RG_HANDLE_ZX) index = 1;

    Color base = (index >= 0) ? ctx->style.axisColor[index]
               : (handle == RG_HANDLE_UNIFORM) ? ctx->style.uniformColor
               : ctx->style.screenColor;

    if (rg_is_active(ctx, mode, handle)) return ctx->style.activeColor;
    if (rg_is_hovered(ctx, mode, handle)) return ctx->style.hoverColor;
    return base;
}

static Matrix rg_savedView;
static Matrix rg_savedProjection;
static bool rg_hasSavedMatrices = false;

static void rg_screen_begin(Vector2 surfaceSize)
{
    rlDrawRenderBatchActive();
    rg_savedView = rlGetMatrixModelview();
    rg_savedProjection = rlGetMatrixProjection();
    rg_hasSavedMatrices = true;

    rlSetMatrixModelview(MatrixIdentity());
    rlSetMatrixProjection(MatrixOrtho(0.0, (double)surfaceSize.x, (double)surfaceSize.y, 0.0, -1.0, 1.0));

    rlMatrixMode(RL_MODELVIEW);
    rlPushMatrix();
    rlLoadIdentity();
    rlDisableDepthTest();
    rlDisableBackfaceCulling();
}

static void rg_screen_end(void)
{
    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
    rlEnableDepthTest();
    rlMatrixMode(RL_MODELVIEW);
    rlPopMatrix();
    if (rg_hasSavedMatrices) {
        rlSetMatrixModelview(rg_savedView);
        rlSetMatrixProjection(rg_savedProjection);
        rg_hasSavedMatrices = false;
    }
    rlMatrixMode(RL_MODELVIEW);
}

static void rg2d_emit_line(Vector2 a, Vector2 b, float width, Color color)
{
    Vector2 d = { b.x - a.x, b.y - a.y };
    float len = sqrtf(d.x*d.x + d.y*d.y);
    if (len < 0.01f) return;
    float h = width*0.5f;
    Vector2 n = { -d.y/len*h, d.x/len*h };
    Vector2 p0 = { a.x + n.x, a.y + n.y };
    Vector2 p1 = { b.x + n.x, b.y + n.y };
    Vector2 p2 = { b.x - n.x, b.y - n.y };
    Vector2 p3 = { a.x - n.x, a.y - n.y };

    rlColor4ub(color.r, color.g, color.b, color.a);
    rlVertex2f(p0.x, p0.y);
    rlVertex2f(p1.x, p1.y);
    rlVertex2f(p2.x, p2.y);
    rlVertex2f(p0.x, p0.y);
    rlVertex2f(p2.x, p2.y);
    rlVertex2f(p3.x, p3.y);
}

static void rg2d_line(Vector2 a, Vector2 b, float width, Color color)
{
    rlBegin(RL_TRIANGLES);
    rg2d_emit_line(a, b, width, color);
    rlEnd();
}

static void rg2d_tri(Vector2 a, Vector2 b, Vector2 c, Color color)
{
    rlBegin(RL_TRIANGLES);
    rlColor4ub(color.r, color.g, color.b, color.a);
    rlVertex2f(a.x, a.y);
    rlVertex2f(b.x, b.y);
    rlVertex2f(c.x, c.y);
    rlEnd();
}

static void rg2d_quad(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color color)
{
    rlBegin(RL_TRIANGLES);
    rlColor4ub(color.r, color.g, color.b, color.a);
    rlVertex2f(a.x, a.y);
    rlVertex2f(b.x, b.y);
    rlVertex2f(c.x, c.y);
    rlVertex2f(a.x, a.y);
    rlVertex2f(c.x, c.y);
    rlVertex2f(d.x, d.y);
    rlEnd();
}

static void rg2d_disc(Vector2 center, float radius, Color color, int segments)
{
    rlBegin(RL_TRIANGLES);
    rlColor4ub(color.r, color.g, color.b, color.a);
    for (int i = 0; i < segments; i++) {
        float a0 = (2.0f*RG_PI*(float)i)/(float)segments;
        float a1 = (2.0f*RG_PI*(float)(i + 1))/(float)segments;
        Vector2 p0 = { center.x + cosf(a0)*radius, center.y + sinf(a0)*radius };
        Vector2 p1 = { center.x + cosf(a1)*radius, center.y + sinf(a1)*radius };
        rlVertex2f(center.x, center.y);
        rlVertex2f(p0.x, p0.y);
        rlVertex2f(p1.x, p1.y);
    }
    rlEnd();
}

static float rg2d_poly_area(const Vector2 *p, int count)
{
    float area = 0.0f;
    for (int i = 0; i < count; i++) {
        const Vector2 *a = &p[i];
        const Vector2 *b = &p[(i + 1)%count];
        area += a->x*b->y - b->x*a->y;
    }
    return area*0.5f;
}

static void rg2d_polyline(const Vector2 *p, int count, float width, Color color, bool closed)
{
    int segments = closed ? count : count - 1;
    rlBegin(RL_TRIANGLES);
    for (int i = 0; i < segments; i++) {
        rg2d_emit_line(p[i], p[(i + 1)%count], width, color);
    }
    rlEnd();
}

static void rg2d_arrow(Vector2 origin, Vector2 tip, float width, Color color)
{
    Vector2 d = { tip.x - origin.x, tip.y - origin.y };
    float len = sqrtf(d.x*d.x + d.y*d.y);
    if (len < 2.0f) return;
    Vector2 dir = { d.x/len, d.y/len };
    float headLen = fminf(fmaxf(width*4.2f, 12.0f), len*0.55f);
    float headHalf = fmaxf(width*2.8f, 6.5f);
    Vector2 base = { tip.x - dir.x*headLen, tip.y - dir.y*headLen };
    Vector2 n = { -dir.y*headHalf, dir.x*headHalf };

    rg2d_line(origin, base, width, color);
    rg2d_tri(tip, (Vector2){ base.x + n.x, base.y + n.y },
             (Vector2){ base.x - n.x, base.y - n.y }, color);
}

static void rg2d_square_handle(Vector2 p, float half, Color fill)
{
    rg2d_quad((Vector2){ p.x - half, p.y - half }, (Vector2){ p.x + half, p.y - half },
              (Vector2){ p.x + half, p.y + half }, (Vector2){ p.x - half, p.y + half }, fill);
}

static void rg2d_ring_shaded(const Vector2 *pts, const bool *front, int segments,
                             float width, Color color, int pass)
{
    Color c = (pass == 1) ? color : rg_alpha(color, (unsigned char)(color.a*RG_RING_BACK_ALPHA));
    float w = (pass == 1) ? width : width*RG_RING_BACK_WIDTH;

    rlBegin(RL_TRIANGLES);
    for (int i = 0; i < segments; i++) {
        if (front[i] == (pass == 1)) rg2d_emit_line(pts[i], pts[i + 1], w, c);
    }
    rlEnd();
}

static void rg_sort_axes(Vector3 axes[3], Vector3 view, int order[3])
{
    float depth[3];
    for (int i = 0; i < 3; i++) {
        depth[i] = Vector3DotProduct(axes[i], view);
        order[i] = i;
    }
    for (int i = 0; i < 3; i++) {
        for (int j = i + 1; j < 3; j++) {
            if (depth[order[j]] > depth[order[i]]) {
                int tmp = order[i];
                order[i] = order[j];
                order[j] = tmp;
            }
        }
    }
}

bool RgUpdateInput(RgContext *ctx, RgTransform *transform, Camera3D camera, Rectangle viewport, RgInput input)
{
    if (ctx == NULL) return false;
    ctx->changed = false;
    ctx->dragBegan = false;
    ctx->dragEnded = false;
    ctx->dragValueValid = false;
    if (transform == NULL || !ctx->enabled) return false;
    if (viewport.width <= 0.0f || viewport.height <= 0.0f) return false;

    ctx->snappingActive = ctx->snapping || input.snapModifier;

    bool wasActive = ctx->active != RG_HANDLE_NONE;
    if (ctx->mode == RG_MODE_NONE ||
        (wasActive && (!rg_mode_has(ctx->mode, ctx->activeMode) || !rg_handle_on(ctx, ctx->active)))) {
        if (wasActive) {
            rg_update_deltas(ctx, *transform);
            ctx->dragEnded = true;
        }
        ctx->active = RG_HANDLE_NONE;
        ctx->activeMode = RG_MODE_NONE;
        ctx->hovered = RG_HANDLE_NONE;
        ctx->hoveredMode = RG_MODE_NONE;
        return false;
    }

    RgTransform before = *transform;
    Vector3 pivot = rg_pivot_position(ctx, *transform);
    float s = ctx->style.axisLength*rg_world_per_pixel(pivot, camera, viewport);
    Vector3 axes[3];
    rg_axes(*transform, ctx->space, axes);

    Vector3 view = Vector3Subtract(camera.target, camera.position);
    if (Vector3LengthSqr(view) < RG_EPSILON) view = (Vector3){ 0.0f, 0.0f, -1.0f };
    view = Vector3Normalize(view);
    bool inFront = Vector3DotProduct(Vector3Subtract(pivot, camera.position), view) > 0.0f;

    Vector2 mouse = input.mouse;
    bool overViewport = CheckCollisionPointRec(mouse, viewport);

    if (ctx->active == RG_HANDLE_NONE) {
        RgMode hoveredMode = RG_MODE_NONE;
        ctx->hovered = (overViewport && inFront)
                     ? rg_pick(ctx, *transform, camera, viewport, mouse, s, axes, &hoveredMode)
                     : RG_HANDLE_NONE;
        ctx->hoveredMode = hoveredMode;
        if (ctx->hovered != RG_HANDLE_NONE && input.mousePressed) {
            rg_begin_drag(ctx, *transform, pivot, camera, viewport, mouse, ctx->hovered, axes, ctx->hoveredMode);
            ctx->dragBegan = true;
        }
    }

    if (ctx->active != RG_HANDLE_NONE) {
        if (input.mouseDown || input.mouseReleased) {
            rg_apply_drag(ctx, transform, camera, viewport, mouse);
        }
        rg_update_deltas(ctx, *transform);
        if (!input.mouseDown) {
            ctx->dragEnded = true;
            ctx->active = RG_HANDLE_NONE;
            ctx->activeMode = RG_MODE_NONE;
            ctx->hovered = RG_HANDLE_NONE;
            ctx->hoveredMode = RG_MODE_NONE;
        }
    }

    ctx->changed = !rg_transform_equal(before, *transform);
    return ctx->changed;
}

bool RgUpdate(RgContext *ctx, RgTransform *transform, Camera3D camera, Rectangle viewport)
{
    RgInput input;
    input.mouse = GetMousePosition();
    input.mouseDown = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    input.mousePressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    input.mouseReleased = IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
    input.snapModifier = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
    return RgUpdateInput(ctx, transform, camera, viewport, input);
}

void RgDrawEx(const RgContext *ctx, RgTransform transform, Camera3D camera, Rectangle viewport, Vector2 surfaceSize)
{
    if (ctx == NULL || !ctx->enabled) return;
    if (viewport.width <= 0.0f || viewport.height <= 0.0f) return;
    if (surfaceSize.x <= 0.0f || surfaceSize.y <= 0.0f) return;
    if (ctx->mode == RG_MODE_NONE) return;

    Vector3 center = rg_pivot_position(ctx, transform);
    Vector3 view = Vector3Subtract(camera.target, camera.position);
    if (Vector3LengthSqr(view) < RG_EPSILON) view = (Vector3){ 0.0f, 0.0f, -1.0f };
    view = Vector3Normalize(view);
    if (Vector3DotProduct(Vector3Subtract(center, camera.position), view) <= 0.0f) return;

    float s = ctx->style.axisLength*rg_world_per_pixel(center, camera, viewport);
    float width = ctx->style.axisThickness;
    Vector3 axes[3];
    rg_axes(transform, ctx->space, axes);
    Vector3 camRight = { 1.0f, 0.0f, 0.0f };
    Vector3 camUp = { 0.0f, 1.0f, 0.0f };
    rg_camera_basis(camera, &camRight, &camUp);

    bool doTranslate = rg_mode_has(ctx->mode, RG_MODE_TRANSLATE);
    bool doRotate = rg_mode_has(ctx->mode, RG_MODE_ROTATE);
    bool doScale = rg_mode_has(ctx->mode, RG_MODE_SCALE);
    bool centerConflict = rg_center_conflict(ctx->mode);
    static const RgHandle planeHandle[3] = { RG_HANDLE_XY, RG_HANDLE_YZ, RG_HANDLE_ZX };

    Vector2 origin = rg_world_to_screen(center, camera, viewport);
    Vector2 tips[3];
    Vector2 planes[3][4];
    bool planeVisible[3] = { false, false, false };
    Vector2 scalePlanes[3][4];
    bool scalePlaneVisible[3] = { false, false, false };
    Vector2 ringPts[3][RG_RING_SEGMENTS + 1];
    bool ringFront[3][RG_RING_SEGMENTS];
    Vector2 screenRing[RG_RING_SEGMENTS];
    int order[3] = { 0, 1, 2 };

    if (doTranslate || doScale) {
        rg_sort_axes(axes, view, order);
        for (int i = 0; i < 3; i++) {
            tips[i] = rg_world_to_screen(Vector3Add(center, Vector3Scale(axes[i], s*RG_AXIS_TIP_RATIO)), camera, viewport);
        }
    }
    if (doTranslate) {
        for (int i = 0; i < 3; i++) {
            if (!rg_plane_on(ctx, (i + 2)%3)) continue;
            Vector3 a = axes[i];
            Vector3 b = axes[(i + 1)%3];
            float off = RG_PLANE_OFFSET*s;
            float size = RG_PLANE_SIZE*s;
            Vector3 w0 = Vector3Add(center, Vector3Add(Vector3Scale(a, off), Vector3Scale(b, off)));
            Vector3 w1 = Vector3Add(center, Vector3Add(Vector3Scale(a, off), Vector3Scale(b, off + size)));
            Vector3 w2 = Vector3Add(center, Vector3Add(Vector3Scale(a, off + size), Vector3Scale(b, off + size)));
            Vector3 w3 = Vector3Add(center, Vector3Add(Vector3Scale(a, off + size), Vector3Scale(b, off)));
            planes[i][0] = rg_world_to_screen(w0, camera, viewport);
            planes[i][1] = rg_world_to_screen(w1, camera, viewport);
            planes[i][2] = rg_world_to_screen(w2, camera, viewport);
            planes[i][3] = rg_world_to_screen(w3, camera, viewport);
            planeVisible[i] = fabsf(rg2d_poly_area(planes[i], 4)) >= RG_PLANE_MIN_AREA;
        }
    }
    if (doScale) {
        for (int i = 0; i < 3; i++) {
            if (!rg_plane_on(ctx, (i + 2)%3)) continue;
            Vector3 a = axes[i];
            Vector3 b = axes[(i + 1)%3];
            float off = RG_SCALE_PLANE_OFFSET*s;
            float size = RG_SCALE_PLANE_SIZE*s;
            Vector3 w0 = Vector3Add(center, Vector3Add(Vector3Scale(a, off), Vector3Scale(b, off)));
            Vector3 w1 = Vector3Add(center, Vector3Add(Vector3Scale(a, off), Vector3Scale(b, off + size)));
            Vector3 w2 = Vector3Add(center, Vector3Add(Vector3Scale(a, off + size), Vector3Scale(b, off + size)));
            Vector3 w3 = Vector3Add(center, Vector3Add(Vector3Scale(a, off + size), Vector3Scale(b, off)));
            scalePlanes[i][0] = rg_world_to_screen(w0, camera, viewport);
            scalePlanes[i][1] = rg_world_to_screen(w1, camera, viewport);
            scalePlanes[i][2] = rg_world_to_screen(w2, camera, viewport);
            scalePlanes[i][3] = rg_world_to_screen(w3, camera, viewport);
            scalePlaneVisible[i] = fabsf(rg2d_poly_area(scalePlanes[i], 4)) >= RG_PLANE_MIN_AREA;
        }
    }
    if (doRotate) {
        for (int i = 0; i < 3; i++) {
            Vector3 u = axes[(i + 1)%3];
            Vector3 v = axes[(i + 2)%3];
            for (int k = 0; k <= RG_RING_SEGMENTS; k++) {
                float angle = (2.0f*RG_PI*(float)k)/(float)RG_RING_SEGMENTS;
                Vector3 wp = Vector3Add(center, Vector3Add(Vector3Scale(u, cosf(angle)*s), Vector3Scale(v, sinf(angle)*s)));
                ringPts[i][k] = rg_world_to_screen(wp, camera, viewport);
                if (k < RG_RING_SEGMENTS) {
                    float midAngle = angle + RG_PI/(float)RG_RING_SEGMENTS;
                    Vector3 mid = Vector3Add(center, Vector3Add(Vector3Scale(u, cosf(midAngle)*s), Vector3Scale(v, sinf(midAngle)*s)));
                    ringFront[i][k] = Vector3DotProduct(Vector3Subtract(mid, center), view) < 0.0f;
                }
            }
        }
        for (int k = 0; k < RG_RING_SEGMENTS; k++) {
            float angle = (2.0f*RG_PI*(float)k)/(float)RG_RING_SEGMENTS;
            Vector3 wp = Vector3Add(center, Vector3Add(Vector3Scale(camRight, cosf(angle)*s*RG_SCREEN_RING_RATIO),
                                                       Vector3Scale(camUp, sinf(angle)*s*RG_SCREEN_RING_RATIO)));
            screenRing[k] = rg_world_to_screen(wp, camera, viewport);
        }
    }

    rg_screen_begin(surfaceSize);

    if (doTranslate) {
        for (int i = 0; i < 3; i++) {
            if (!planeVisible[i] || !rg_plane_on(ctx, (i + 2)%3)) continue;
            RgHandle h = planeHandle[i];
            Color base = rg_axis_color(ctx, RG_MODE_TRANSLATE, h);
            unsigned char alpha = rg_is_active(ctx, RG_MODE_TRANSLATE, h) ? RG_PLANE_FILL_ALPHA_ACTIVE
                                : rg_is_hovered(ctx, RG_MODE_TRANSLATE, h) ? RG_PLANE_FILL_ALPHA_HOVER
                                : RG_PLANE_FILL_ALPHA;
            rg2d_quad(planes[i][0], planes[i][1], planes[i][2], planes[i][3], rg_alpha(base, alpha));
        }

        for (int k = 0; k < 3; k++) {
            int i = order[k];
            if (!rg_axis_on(ctx, i)) continue;
            RgHandle h = (RgHandle)(RG_HANDLE_X + i);
            Color color = rg_axis_color(ctx, RG_MODE_TRANSLATE, h);
            float boost = (rg_is_hovered(ctx, RG_MODE_TRANSLATE, h) || rg_is_active(ctx, RG_MODE_TRANSLATE, h))
                        ? RG_HOVER_BOOST : 1.0f;
            rg2d_arrow(origin, tips[i], width*boost, color);
        }
    }

    if (doScale) {
        for (int i = 0; i < 3; i++) {
            if (!scalePlaneVisible[i] || !rg_plane_on(ctx, (i + 2)%3)) continue;
            RgHandle h = planeHandle[i];
            Color base = rg_axis_color(ctx, RG_MODE_SCALE, h);
            unsigned char alpha = rg_is_active(ctx, RG_MODE_SCALE, h) ? RG_SCALE_PLANE_FILL_ALPHA_ACTIVE
                                : rg_is_hovered(ctx, RG_MODE_SCALE, h) ? RG_SCALE_PLANE_FILL_ALPHA_HOVER
                                : RG_SCALE_PLANE_FILL_ALPHA;
            rg2d_quad(scalePlanes[i][0], scalePlanes[i][1], scalePlanes[i][2], scalePlanes[i][3], rg_alpha(base, alpha));
        }

        for (int k = 0; k < 3; k++) {
            int i = order[k];
            if (!rg_axis_on(ctx, i)) continue;
            RgHandle h = (RgHandle)(RG_HANDLE_X + i);
            Color color = rg_axis_color(ctx, RG_MODE_SCALE, h);
            float boost = (rg_is_hovered(ctx, RG_MODE_SCALE, h) || rg_is_active(ctx, RG_MODE_SCALE, h))
                        ? RG_HOVER_BOOST : 1.0f;
            Vector2 tip = tips[i];
            Vector2 d = { tip.x - origin.x, tip.y - origin.y };
            float len = sqrtf(d.x*d.x + d.y*d.y);
            Vector2 end = tip;
            if (len > 4.0f) {
                Vector2 dir = { d.x/len, d.y/len };
                end = (Vector2){ tip.x - dir.x*ctx->style.handleSize*RG_SCALE_LINE_END_RATIO,
                                 tip.y - dir.y*ctx->style.handleSize*RG_SCALE_LINE_END_RATIO };
            }
            if (len > 2.0f) rg2d_line(origin, end, width*boost, color);
            rg2d_square_handle(tip, ctx->style.handleSize*0.5f*boost, color);
        }
    }

    if (doRotate) {
        for (int pass = 0; pass < 2; pass++) {
            for (int i = 0; i < 3; i++) {
                if (!rg_axis_on(ctx, i)) continue;
                RgHandle h = (RgHandle)(RG_HANDLE_X + i);
                Color color = rg_axis_color(ctx, RG_MODE_ROTATE, h);
                float boost = (rg_is_hovered(ctx, RG_MODE_ROTATE, h) || rg_is_active(ctx, RG_MODE_ROTATE, h))
                            ? RG_ROTATE_HOVER_BOOST : 1.0f;
                rg2d_ring_shaded(ringPts[i], ringFront[i], RG_RING_SEGMENTS, width*RG_RING_WIDTH*boost, color, pass);
            }
        }

        Color screen = rg_axis_color(ctx, RG_MODE_ROTATE, RG_HANDLE_SCREEN);
        rg2d_polyline(screenRing, RG_RING_SEGMENTS, width*RG_SCREEN_RING_WIDTH,
                      rg_alpha(screen, RG_SCREEN_RING_ALPHA), true);
        rg2d_disc(origin, RG_ROTATE_CENTER_RADIUS, screen, 16);
    }

    if (doTranslate && !centerConflict) {
        Color screen = rg_axis_color(ctx, RG_MODE_TRANSLATE, RG_HANDLE_SCREEN);
        rg2d_square_handle(origin, ctx->style.centerRadius*RG_CENTER_HANDLE_RATIO, screen);
    }
    if (doScale && !centerConflict) {
        Color uniform = rg_axis_color(ctx, RG_MODE_SCALE, RG_HANDLE_UNIFORM);
        rg2d_square_handle(origin, ctx->style.handleSize*RG_UNIFORM_HANDLE_RATIO, uniform);
    }

    if (ctx->style.showLabels && (doTranslate || doScale)) {
        RgMode labelMode = doTranslate ? RG_MODE_TRANSLATE : RG_MODE_SCALE;
        int fontSize = (int)ctx->style.labelSize;
        for (int i = 0; i < 3; i++) {
            if (!rg_axis_on(ctx, i)) continue;
            Vector2 d = { tips[i].x - origin.x, tips[i].y - origin.y };
            float len = sqrtf(d.x*d.x + d.y*d.y);
            if (len < 4.0f) continue;
            Vector2 dir = { d.x/len, d.y/len };
            const char *text = (i == 0) ? "X" : (i == 1) ? "Y" : "Z";
            int textWidth = MeasureText(text, fontSize);
            float lx = tips[i].x + dir.x*(ctx->style.labelSize + 4.0f) - textWidth*0.5f;
            float ly = tips[i].y + dir.y*(ctx->style.labelSize + 4.0f) - fontSize*0.5f;
            Color color = rg_axis_color(ctx, labelMode, (RgHandle)(RG_HANDLE_X + i));
            color.a = 240;
            DrawText(text, (int)lx, (int)ly, fontSize, color);
        }
    }

    rg_screen_end();
}

void RgDraw(const RgContext *ctx, RgTransform transform, Camera3D camera, Rectangle viewport)
{
    RgDrawEx(ctx, transform, camera, viewport, (Vector2){ (float)GetScreenWidth(), (float)GetScreenHeight() });
}

bool RgManipulate(RgContext *ctx, RgTransform *transform, Camera3D camera, Rectangle viewport)
{
    bool changed = RgUpdate(ctx, transform, camera, viewport);
    RgDraw(ctx, *transform, camera, viewport);
    return changed;
}

bool RgManipulateEx(RgContext *ctx, RgTransform *transform, Camera3D camera, Rectangle viewport, Vector2 surfaceSize)
{
    bool changed = RgUpdate(ctx, transform, camera, viewport);
    RgDrawEx(ctx, *transform, camera, viewport, surfaceSize);
    return changed;
}

void RgDrawBoundsEx(BoundingBox bounds, Camera3D camera, Rectangle viewport, Vector2 surfaceSize, Color color)
{
    if (viewport.width <= 0.0f || viewport.height <= 0.0f) return;
    if (surfaceSize.x <= 0.0f || surfaceSize.y <= 0.0f) return;

    Vector3 c[8] = {
        { bounds.min.x, bounds.min.y, bounds.min.z },
        { bounds.min.x, bounds.min.y, bounds.max.z },
        { bounds.min.x, bounds.max.y, bounds.min.z },
        { bounds.min.x, bounds.max.y, bounds.max.z },
        { bounds.max.x, bounds.min.y, bounds.min.z },
        { bounds.max.x, bounds.min.y, bounds.max.z },
        { bounds.max.x, bounds.max.y, bounds.min.z },
        { bounds.max.x, bounds.max.y, bounds.max.z }
    };
    Vector2 s[8];
    for (int i = 0; i < 8; i++) s[i] = rg_world_to_screen(c[i], camera, viewport);

    static const int edges[12][2] = {
        { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 },
        { 0, 2 }, { 1, 3 }, { 4, 6 }, { 5, 7 },
        { 0, 1 }, { 2, 3 }, { 4, 5 }, { 6, 7 }
    };

    rg_screen_begin(surfaceSize);
    for (int i = 0; i < 12; i++) {
        rg2d_line(s[edges[i][0]], s[edges[i][1]], 1.5f, color);
    }
    rg_screen_end();
}

void RgDrawBounds(BoundingBox bounds, Camera3D camera, Rectangle viewport, Color color)
{
    RgDrawBoundsEx(bounds, camera, viewport,
                   (Vector2){ (float)GetScreenWidth(), (float)GetScreenHeight() }, color);
}

static Color rg_grid_color(Vector3 p, Vector3 center, float fadeDistance, Color color)
{
    if (fadeDistance <= 0.0f) return color;
    float dx = p.x - center.x;
    float dz = p.z - center.z;
    float t = sqrtf(dx*dx + dz*dz)/fadeDistance;
    if (t >= 1.0f) color.a = 0;
    else color.a = (unsigned char)(color.a*(1.0f - t));
    return color;
}

static void rg_grid_line(Vector3 a, Vector3 b, Color color)
{
    rlColor4ub(color.r, color.g, color.b, color.a);
    rlVertex3f(a.x, a.y, a.z);
    rlVertex3f(b.x, b.y, b.z);
}

void RgDrawGridEx(Vector3 center, int halfLines, float spacing, float fadeDistance, Color color)
{
    if (halfLines <= 0 || spacing <= 0.0f) return;

    Color xAxis = { 222, 64, 64, 255 };
    Color zAxis = { 66, 120, 236, 255 };
    float extent = (float)halfLines*spacing;
    float y = center.y + 0.002f;

    rlBegin(RL_LINES);
    for (int i = -halfLines; i <= halfLines; i++) {
        float v = (float)i*spacing;

        Vector3 a = { center.x - extent, y, center.z + v };
        Vector3 b = { center.x + extent, y, center.z + v };
        Color c = (i == 0) ? xAxis : color;
        rg_grid_line(a, b, rg_grid_color((Vector3){ center.x, y, center.z + v }, center, fadeDistance, c));

        a = (Vector3){ center.x + v, y, center.z - extent };
        b = (Vector3){ center.x + v, y, center.z + extent };
        c = (i == 0) ? zAxis : color;
        rg_grid_line(a, b, rg_grid_color((Vector3){ center.x + v, y, center.z }, center, fadeDistance, c));
    }
    rlEnd();
}

void RgDrawInfiniteGrid(Camera3D camera, float spacing, float fadeDistance, Color color)
{
    if (spacing <= 0.0f || fadeDistance <= 0.0f) return;
    Vector3 center = camera.target;
    center.x = roundf(center.x/spacing)*spacing;
    center.z = roundf(center.z/spacing)*spacing;
    center.y = 0.0f;
    int halfLines = (int)ceilf(fadeDistance/spacing);
    RgDrawGridEx(center, halfLines, spacing, fadeDistance, color);
}

void RgDrawGrid(int halfLines, float spacing, Color color)
{
    RgDrawGridEx((Vector3){ 0.0f, 0.0f, 0.0f }, halfLines, spacing, 0.0f, color);
}

#endif // RAYGIZMO_IMPLEMENTATION
