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

static void test_defaults(void)
{
    RgContext ctx = RgContextDefault();
    CHECK(ctx.mode == RG_MODE_TRANSLATE);
    CHECK(ctx.space == RG_SPACE_WORLD);
    CHECK(ctx.pivot == RG_PIVOT_ORIGIN);
    CHECK(ctx.axisMask == RG_AXIS_ALL);
    CHECK(!ctx.snapAbsolute);
    CHECK(!ctx.dragBegan);
    CHECK(!ctx.dragEnded);
    CHECK(!ctx.dragValueValid);
    CHECK(ctx.style.labelSize > 0.0f);
    CHECK(!ctx.style.showLabels);
    CHECK(ctx.hoveredMode == RG_MODE_NONE);
    CHECK(ctx.activeMode == RG_MODE_NONE);
    CHECK(RG_MODE_NONE == 0);
    CHECK((RG_MODE_ALL & RG_MODE_TRANSLATE) != 0);
    CHECK((RG_MODE_ALL & RG_MODE_ROTATE) != 0);
    CHECK((RG_MODE_ALL & RG_MODE_SCALE) != 0);
    CHECK((RG_MODE_TRANSLATE & RG_MODE_ROTATE) == 0);
    CHECK(ctx.enabled);
    CHECK(!ctx.snapping);
    CHECK(ctx.hovered == RG_HANDLE_NONE);
    CHECK(ctx.active == RG_HANDLE_NONE);
    CHECK(ctx.style.axisLength > 0.0f);
    CHECK(ctx.style.pickRadius > 0.0f);
    CHECK(ctx.style.axisColor[0].r > ctx.style.axisColor[0].b);

    CHECK(!RgIsDragging(&ctx));
    CHECK(!RgIsHovering(&ctx));
    ctx.active = RG_HANDLE_X;
    ctx.hovered = RG_HANDLE_Y;
    CHECK(RgIsDragging(&ctx));
    CHECK(RgIsHovering(&ctx));
}

static void test_transform(void)
{
    RgTransform identity = RgTransformIdentity();
    CHECK_NEAR(identity.position.x, 0.0f, 1e-6f);
    CHECK_NEAR(identity.scale.y, 1.0f, 1e-6f);
    CHECK_NEAR(identity.rotation.w, 1.0f, 1e-6f);

    RgTransform t = RgTransformIdentity();
    t.position = (Vector3){ 1.0f, -2.0f, 3.5f };
    t.rotation = QuaternionFromAxisAngle(Vector3Normalize((Vector3){ 1.0f, 2.0f, 3.0f }), 0.7f);
    t.scale = (Vector3){ 2.0f, 3.0f, 4.0f };

    RgTransform back = RgTransformFromMatrix(RgTransformToMatrix(t));
    CHECK_NEAR(back.position.x, t.position.x, 1e-4f);
    CHECK_NEAR(back.position.y, t.position.y, 1e-4f);
    CHECK_NEAR(back.position.z, t.position.z, 1e-4f);
    CHECK_NEAR(back.scale.x, t.scale.x, 1e-4f);
    CHECK_NEAR(back.scale.y, t.scale.y, 1e-4f);
    CHECK_NEAR(back.scale.z, t.scale.z, 1e-4f);
    CHECK(rg_transform_equal(t, back));

    Matrix m = RgTransformToMatrix(t);
    Vector3 origin = { m.m12, m.m13, m.m14 };
    CHECK_NEAR(origin.x, t.position.x, 1e-4f);
    CHECK_NEAR(origin.y, t.position.y, 1e-4f);
    CHECK_NEAR(origin.z, t.position.z, 1e-4f);

    RgTransform negated = t;
    negated.rotation.x = -t.rotation.x;
    negated.rotation.y = -t.rotation.y;
    negated.rotation.z = -t.rotation.z;
    negated.rotation.w = -t.rotation.w;
    CHECK(rg_transform_equal(t, negated));
}

static void test_snap_and_angles(void)
{
    CHECK_NEAR(rg_snapf(1.24f, 0.5f), 1.0f, 1e-6f);
    CHECK_NEAR(rg_snapf(1.26f, 0.5f), 1.5f, 1e-6f);
    CHECK_NEAR(rg_snapf(-1.24f, 0.5f), -1.0f, 1e-6f);
    CHECK_NEAR(rg_snapf(7.0f, 0.0f), 7.0f, 1e-6f);

    CHECK_NEAR(rg_wrap_angle(0.5f), 0.5f, 1e-6f);
    CHECK_NEAR(rg_wrap_angle(4.0f), 4.0f - 2.0f*RG_PI, 1e-5f);
    CHECK_NEAR(rg_wrap_angle(-4.0f), -4.0f + 2.0f*RG_PI, 1e-5f);

    CHECK_NEAR(rg_clampf(5.0f, 0.0f, 1.0f), 1.0f, 1e-6f);
    CHECK_NEAR(rg_clampf(-2.0f, 0.0f, 1.0f), 0.0f, 1e-6f);
    CHECK_NEAR(rg_clampf(0.4f, 0.0f, 1.0f), 0.4f, 1e-6f);
}

static void test_screen_geometry(void)
{
    CHECK_NEAR(rg_point_segment_distance((Vector2){ 0.5f, 1.0f }, (Vector2){ 0.0f, 0.0f }, (Vector2){ 1.0f, 0.0f }), 1.0f, 1e-5f);
    CHECK_NEAR(rg_point_segment_distance((Vector2){ 2.0f, 0.0f }, (Vector2){ 0.0f, 0.0f }, (Vector2){ 1.0f, 0.0f }), 1.0f, 1e-5f);
    CHECK_NEAR(rg_point_segment_distance((Vector2){ 0.0f, 0.0f }, (Vector2){ 0.0f, 0.0f }, (Vector2){ 1.0f, 0.0f }), 0.0f, 1e-5f);

    Vector2 quad[4] = {
        { 0.0f, 0.0f },
        { 10.0f, 0.0f },
        { 10.0f, 10.0f },
        { 0.0f, 10.0f }
    };
    CHECK(rg_point_in_quad((Vector2){ 5.0f, 5.0f }, quad));
    CHECK(!rg_point_in_quad((Vector2){ 15.0f, 5.0f }, quad));
    CHECK(!rg_point_in_quad((Vector2){ -1.0f, 5.0f }, quad));
}

static void test_ray_math(void)
{
    Ray ray = { { 0.0f, 0.0f, 5.0f }, { 0.0f, 0.0f, -1.0f } };
    Vector3 hit;
    CHECK(rg_ray_plane(ray, (Vector3){ 0.0f, 0.0f, 0.0f }, (Vector3){ 0.0f, 0.0f, 1.0f }, &hit));
    CHECK_NEAR(hit.x, 0.0f, 1e-5f);
    CHECK_NEAR(hit.y, 0.0f, 1e-5f);
    CHECK_NEAR(hit.z, 0.0f, 1e-5f);

    Ray parallel = { { 0.0f, 0.0f, 5.0f }, { 1.0f, 0.0f, 0.0f } };
    CHECK(!rg_ray_plane(parallel, (Vector3){ 0.0f, 0.0f, 0.0f }, (Vector3){ 0.0f, 0.0f, 1.0f }, &hit));

    Ray behind = { { 0.0f, 0.0f, 5.0f }, { 0.0f, 0.0f, 1.0f } };
    CHECK(!rg_ray_plane(behind, (Vector3){ 0.0f, 0.0f, 0.0f }, (Vector3){ 0.0f, 0.0f, 1.0f }, &hit));

    float param = 0.0f;
    Ray sideRay = { { 3.0f, 2.0f, 0.0f }, { 0.0f, -1.0f, 0.0f } };
    CHECK(rg_ray_line_param(sideRay, (Vector3){ 0.0f, 0.0f, 0.0f }, (Vector3){ 1.0f, 0.0f, 0.0f }, &param));
    CHECK_NEAR(param, 3.0f, 1e-4f);

    Ray downRay = { { 0.0f, 2.0f, 0.0f }, { 0.0f, -1.0f, 0.0f } };
    CHECK(rg_ray_line_param(downRay, (Vector3){ 0.0f, 0.0f, 0.0f }, (Vector3){ 1.0f, 0.0f, 0.0f }, &param));
    CHECK_NEAR(param, 0.0f, 1e-4f);

    Ray lineRay = { { 0.0f, 1.0f, 0.0f }, { 1.0f, 0.0f, 0.0f } };
    CHECK(!rg_ray_line_param(lineRay, (Vector3){ 0.0f, 0.0f, 0.0f }, (Vector3){ 1.0f, 0.0f, 0.0f }, &param));
}

static void test_plane_basis(void)
{
    Vector3 normals[3] = {
        { 0.0f, 0.0f, 1.0f },
        { 1.0f, 0.0f, 0.0f },
        { 0.3f, 0.8f, -0.5f }
    };
    for (int i = 0; i < 3; i++) {
        Vector3 n = Vector3Normalize(normals[i]);
        Vector3 u, v;
        rg_plane_basis(n, &u, &v);
        CHECK_NEAR(Vector3Length(u), 1.0f, 1e-4f);
        CHECK_NEAR(Vector3Length(v), 1.0f, 1e-4f);
        CHECK_NEAR(Vector3DotProduct(u, n), 0.0f, 1e-4f);
        CHECK_NEAR(Vector3DotProduct(v, n), 0.0f, 1e-4f);
        CHECK_NEAR(Vector3DotProduct(u, v), 0.0f, 1e-4f);
    }

    Vector3 u, v;
    rg_plane_basis((Vector3){ 0.0f, 0.0f, 1.0f }, &u, &v);
    Vector3 p = { 1.0f, 0.0f, 0.0f };
    CHECK_NEAR(rg_plane_angle(p, (Vector3){ 0.0f, 0.0f, 0.0f }, u, v), 0.0f, 1e-4f);
}

static void test_empty_viewport(void)
{
    RgContext ctx = RgContextDefault();
    RgTransform t = RgTransformIdentity();
    Camera3D camera = { 0 };
    CHECK(!RgUpdate(&ctx, &t, camera, (Rectangle){ 0.0f, 0.0f, 0.0f, 0.0f }));
    CHECK(!ctx.changed);
}

static void test_axes(void)
{
    RgTransform t = RgTransformIdentity();
    Vector3 axes[3];
    rg_axes(t, RG_SPACE_WORLD, axes);
    CHECK_NEAR(axes[0].x, 1.0f, 1e-5f);
    CHECK_NEAR(axes[1].y, 1.0f, 1e-5f);
    CHECK_NEAR(axes[2].z, 1.0f, 1e-5f);

    t.rotation = QuaternionFromAxisAngle((Vector3){ 0.0f, 1.0f, 0.0f }, RG_PI*0.5f);
    rg_axes(t, RG_SPACE_LOCAL, axes);
    CHECK_NEAR(Vector3Length(axes[0]), 1.0f, 1e-5f);
    CHECK_NEAR(Vector3Length(axes[1]), 1.0f, 1e-5f);
    CHECK_NEAR(Vector3Length(axes[2]), 1.0f, 1e-5f);
    CHECK_NEAR(Vector3DotProduct(axes[0], axes[1]), 0.0f, 1e-5f);
    CHECK_NEAR(Vector3DotProduct(axes[0], axes[2]), 0.0f, 1e-5f);
    CHECK_NEAR(Vector3DotProduct(axes[1], axes[2]), 0.0f, 1e-5f);

    rg_axes(t, RG_SPACE_WORLD, axes);
    CHECK_NEAR(axes[0].x, 1.0f, 1e-5f);
    CHECK_NEAR(axes[2].z, 1.0f, 1e-5f);
}

int main(void)
{
    test_defaults();
    test_transform();
    test_snap_and_angles();
    test_screen_geometry();
    test_ray_math();
    test_plane_basis();
    test_empty_viewport();
    test_axes();

    if (failures == 0) {
        printf("raygizmo: all tests passed\n");
        return 0;
    }
    printf("raygizmo: %d test(s) failed\n", failures);
    return 1;
}
