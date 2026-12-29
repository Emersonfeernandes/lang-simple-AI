#include "si_renderer.h"
#include "../core/si_platform_internal.h"
#include "../core/si_timer.h"
#include "../3d/si_renderer3d.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static GLuint  g_hud_font_base = 0;
static bool    g_hud_font_init = false;
static SiColor g_clear_color   = { 0.96f, 0.96f, 0.96f, 1.0f };
static bool    g_mode_2d       = false;
static SiVec3  g_light_dir     = { 0.4f, 0.8f, 0.5f };
static SiColor g_light_diffuse = { 0.85f, 0.85f, 0.85f, 1.0f };
static SiColor g_light_ambient = { 0.35f, 0.35f, 0.35f, 1.0f };
static SiColor g_fog_color     = { 0.78f, 0.78f, 0.78f, 1.0f };
static float   g_fog_density   = 0.0f;

void si_renderer_set_clear_color(SiColor col) { g_clear_color = col; }
SiColor si_renderer_get_clear_color(void)     { return g_clear_color; }
void si_renderer_set_mode_2d(bool enabled)    { g_mode_2d = enabled; }
bool si_renderer_is_mode_2d(void)             { return g_mode_2d; }

void si_light_set_dir(SiVec3 dir, SiColor col, float intensity) {
    g_light_dir = dir;
    float s = intensity > 0.0f ? intensity : 0.0f;
    g_light_diffuse = (SiColor){ col.r * s, col.g * s, col.b * s, 1.0f };
}

SiVec3  si_light_get_dir(void)     { return g_light_dir; }
SiColor si_light_get_diffuse(void) { return g_light_diffuse; }

void si_light_set_ambient(SiColor col) {
    g_light_ambient = col;
}

void si_fog_set(SiColor col, float density) {
    g_fog_color = col;
    g_fog_density = density > 0.0f ? density : 0.0f;
}

static void ensure_hud_font(void) {
    if (g_hud_font_init || !g_si_plat.hdc) return;
    g_hud_font_init = true;
    g_hud_font_base = glGenLists(96);
    HFONT font = CreateFontA(
        -20, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
        ANSI_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
        ANTIALIASED_QUALITY, FF_DONTCARE | DEFAULT_PITCH, "Consolas"
    );
    HFONT old_font = (HFONT)SelectObject(g_si_plat.hdc, font);
    wglUseFontBitmapsA(g_si_plat.hdc, 32, 96, g_hud_font_base);
    SelectObject(g_si_plat.hdc, old_font);
    DeleteObject(font);
}

static void make_perspective(float m[16], float fovy_deg, float aspect, float znear, float zfar) {
    memset(m, 0, 16 * sizeof(float));
    float f = 1.0f / tanf(fovy_deg * 0.5f * (float)(M_PI / 180.0));
    m[0]  = f / (aspect > 0.001f ? aspect : 1.0f);
    m[5]  = f;
    m[10] = (zfar + znear) / (znear - zfar);
    m[11] = -1.0f;
    m[14] = (2.0f * zfar * znear) / (znear - zfar);
}

static void make_look_at(float m[16], SiVec3 eye, SiVec3 target, SiVec3 up) {
    float fx = target.x - eye.x, fy = target.y - eye.y, fz = target.z - eye.z;
    float fl = sqrtf(fx * fx + fy * fy + fz * fz);
    if (fl < 1e-6f) { fx = 0; fy = 0; fz = -1; fl = 1; }
    fx /= fl; fy /= fl; fz /= fl;

    /* s = normalize(cross(f, up)) */
    float sx = fy * up.z - fz * up.y;
    float sy = fz * up.x - fx * up.z;
    float sz = fx * up.y - fy * up.x;
    float sl = sqrtf(sx * sx + sy * sy + sz * sz);
    if (sl < 1e-6f) { sx = 1; sy = 0; sz = 0; sl = 1; }
    sx /= sl; sy /= sl; sz /= sl;

    /* u = cross(s, f) */
    float ux = sy * fz - sz * fy;
    float uy = sz * fx - sx * fz;
    float uz = sx * fy - sy * fx;

    m[0] = sx;  m[4] = sy;  m[8]  = sz;  m[12] = -(sx * eye.x + sy * eye.y + sz * eye.z);
    m[1] = ux;  m[5] = uy;  m[9]  = uz;  m[13] = -(ux * eye.x + uy * eye.y + uz * eye.z);
    m[2] = -fx; m[6] = -fy; m[10] = -fz; m[14] =  (fx * eye.x + fy * eye.y + fz * eye.z);
    m[3] = 0;   m[7] = 0;   m[11] = 0;   m[15] = 1.0f;
}

static void quat_to_gl_matrix(SiQuat q, float m[16]) {
    float x = q.x, y = q.y, z = q.z, w = q.w;
    float xx = x * x, yy = y * y, zz = z * z;
    float xy = x * y, xz = x * z, yz = y * z;
    float wx = w * x, wy = w * y, wz = w * z;

    m[0]  = 1.0f - 2.0f * (yy + zz);
    m[1]  = 2.0f * (xy + wz);
    m[2]  = 2.0f * (xz - wy);
    m[3]  = 0.0f;

    m[4]  = 2.0f * (xy - wz);
    m[5]  = 1.0f - 2.0f * (xx + zz);
    m[6]  = 2.0f * (yz + wx);
    m[7]  = 0.0f;

    m[8]  = 2.0f * (xz + wy);
    m[9]  = 2.0f * (yz - wx);
    m[10] = 1.0f - 2.0f * (xx + yy);
    m[11] = 0.0f;

    m[12] = 0.0f; m[13] = 0.0f; m[14] = 0.0f; m[15] = 1.0f;
}

static void draw_unit_cube_lit(void) {
    static const float k_pos[24 * 3] = {
        -0.5f,-0.5f, 0.5f,  0.5f,-0.5f, 0.5f,  0.5f, 0.5f, 0.5f, -0.5f, 0.5f, 0.5f,
         0.5f,-0.5f,-0.5f, -0.5f,-0.5f,-0.5f, -0.5f, 0.5f,-0.5f,  0.5f, 0.5f,-0.5f,
        -0.5f, 0.5f, 0.5f,  0.5f, 0.5f, 0.5f,  0.5f, 0.5f,-0.5f, -0.5f, 0.5f,-0.5f,
        -0.5f,-0.5f,-0.5f,  0.5f,-0.5f,-0.5f,  0.5f,-0.5f, 0.5f, -0.5f,-0.5f, 0.5f,
         0.5f,-0.5f, 0.5f,  0.5f,-0.5f,-0.5f,  0.5f, 0.5f,-0.5f,  0.5f, 0.5f, 0.5f,
        -0.5f,-0.5f,-0.5f, -0.5f,-0.5f, 0.5f, -0.5f, 0.5f, 0.5f, -0.5f, 0.5f,-0.5f
    };
    static const float k_nrm[24 * 3] = {
         0, 0, 1,  0, 0, 1,  0, 0, 1,  0, 0, 1,
         0, 0,-1,  0, 0,-1,  0, 0,-1,  0, 0,-1,
         0, 1, 0,  0, 1, 0,  0, 1, 0,  0, 1, 0,
         0,-1, 0,  0,-1, 0,  0,-1, 0,  0,-1, 0,
         1, 0, 0,  1, 0, 0,  1, 0, 0,  1, 0, 0,
        -1, 0, 0, -1, 0, 0, -1, 0, 0, -1, 0, 0
    };
    static const GLushort k_idx[36] = {
         0, 1, 2,  0, 2, 3,   4, 5, 6,  4, 6, 7,
         8, 9,10,  8,10,11,  12,13,14, 12,14,15,
        16,17,18, 16,18,19,  20,21,22, 20,22,23
    };

    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_NORMAL_ARRAY);
    glVertexPointer(3, GL_FLOAT, 0, k_pos);
    glNormalPointer(GL_FLOAT, 0, k_nrm);
    glDrawElements(GL_TRIANGLES, 36, GL_UNSIGNED_SHORT, k_idx);
    glDisableClientState(GL_NORMAL_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);
}

static void draw_grid(int half_slices, float spacing) {
    glDisable(GL_LIGHTING);
    glBegin(GL_LINES);
    for (int i = -half_slices; i <= half_slices; i++) {
        float c = (i == 0) ? 0.35f : 0.72f;
        glColor3f(c, c, c);
        float p = (float)i * spacing;
        float ext = (float)half_slices * spacing;
        glVertex3f(p, 0.0f, -ext);
        glVertex3f(p, 0.0f,  ext);
        glVertex3f(-ext, 0.0f, p);
        glVertex3f( ext, 0.0f, p);
    }
    glEnd();
}

void si_renderer_begin_frame(SiColor clear_color) {
    glViewport(0, 0, g_si_plat.width, g_si_plat.height);
    glClearColor(clear_color.r, clear_color.g, clear_color.b, clear_color.a);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void si_renderer_end_frame(void) {
    si_platform_swap_and_pace();
}

void si_renderer_render_engine_3d(SiEngineContext* engine) {
    if (!engine) return;

    /* 0. Dynamic Shadow Map Pass (2048x2048 Depth FBO from directional light) */
    si_renderer3d_render_shadow_pass(engine->cam_target, g_light_dir);
    glViewport(0, 0, g_si_plat.width > 0 ? g_si_plat.width : 1280,
               g_si_plat.height > 0 ? g_si_plat.height : 720);

    float aspect = (g_si_plat.height > 0)
        ? ((float)g_si_plat.width / (float)g_si_plat.height)
        : (16.0f / 9.0f);
    float fov = engine->cam_fov > 1.0f ? engine->cam_fov : 45.0f;

    float proj[16], view[16], vp[16];
    make_perspective(proj, fov, aspect, 0.35f, 2500.0f);
    make_look_at(view, engine->cam_pos, engine->cam_target, (SiVec3){ 0.0f, 1.0f, 0.0f });

    /* Compute View-Projection matrix for 3D Frustum Culling */
    for (int c = 0; c < 4; c++) {
        for (int r = 0; r < 4; r++) {
            vp[c * 4 + r] =
                proj[0 * 4 + r] * view[c * 4 + 0] +
                proj[1 * 4 + r] * view[c * 4 + 1] +
                proj[2 * 4 + r] * view[c * 4 + 2] +
                proj[3 * 4 + r] * view[c * 4 + 3];
        }
    }
    si_renderer3d_set_frustum(vp);

    glEnable(GL_DEPTH_TEST);
    glDisable(GL_TEXTURE_2D);

    if (g_fog_density > 0.0f) {
        const float fc[4] = { g_fog_color.r, g_fog_color.g, g_fog_color.b, 1.0f };
        glEnable(GL_FOG);
        glFogi(GL_FOG_MODE, GL_EXP2);
        glFogfv(GL_FOG_COLOR, fc);
        glFogf(GL_FOG_DENSITY, g_fog_density);
    } else {
        glDisable(GL_FOG);
    }

    glMatrixMode(GL_PROJECTION);
    glLoadMatrixf(proj);
    glMatrixMode(GL_MODELVIEW);
    glLoadMatrixf(view);

    /* 1. Ground reference grid + dynamic shadow receiver */
    draw_grid(10, 1.0f);
    si_renderer3d_draw_ground_shadow(engine->cam_target);

    /* 2. Directional lighting for 3D entities */
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    const float light_dir[4] = { g_light_dir.x, g_light_dir.y, g_light_dir.z, 0.0f };
    const float light_amb[4] = { g_light_ambient.r, g_light_ambient.g, g_light_ambient.b, 1.0f };
    const float light_dif[4] = { g_light_diffuse.r, g_light_diffuse.g, g_light_diffuse.b, 1.0f };
    glLightfv(GL_LIGHT0, GL_POSITION, light_dir);
    glLightfv(GL_LIGHT0, GL_AMBIENT,  light_amb);
    glLightfv(GL_LIGHT0, GL_DIFFUSE,  light_dif);

    /* 3. Active entities */
    for (int i = 0; i < SI_ENGINE_MAX_ENTITIES; i++) {
        SiEntitySlot* e = &engine->entities[i];
        if (!e->occupied || !e->active) continue;

        float rot_m[16];
        quat_to_gl_matrix(e->rot, rot_m);

        glPushMatrix();
        glTranslatef(e->pos.x, e->pos.y, e->pos.z);
        glMultMatrixf(rot_m);
        glScalef(e->scale.x, e->scale.y, e->scale.z);
        glColor4f(e->tint.r, e->tint.g, e->tint.b, e->tint.a);
        draw_unit_cube_lit();
        glPopMatrix();
    }

    /* 3.5 Queued 3D models (from .si scripts via model_draw / model_draw_ex) */
    si_renderer3d_flush();

    /* 4. Debug lines */
    glDisable(GL_LIGHTING);
    glLineWidth(2.0f);
    glBegin(GL_LINES);
    for (int i = 0; i < engine->debug_line_count; i++) {
        SiDebugLine* dl = &engine->debug_lines[i];
        if (dl->time_left <= 0.0f) continue;
        glColor4f(dl->color.r, dl->color.g, dl->color.b, dl->color.a);
        glVertex3f(dl->start.x, dl->start.y, dl->start.z);
        glVertex3f(dl->end.x,   dl->end.y,   dl->end.z);
    }
    glEnd();
    glLineWidth(1.0f);
    glDisable(GL_FOG);
}

void si_renderer_draw_text(const char* text, int x, int y, int font_size, SiColor col) {
    (void)font_size;
    if (!text || !text[0]) return;
    ensure_hud_font();
    if (!g_hud_font_base) return;

    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_TEXTURE_2D);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, (double)g_si_plat.width, (double)g_si_plat.height, 0.0, -1.0, 1.0);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glColor4f(col.r, col.g, col.b, col.a);
    glRasterPos2i(x, y + 16);
    glPushAttrib(GL_LIST_BIT);
    glListBase(g_hud_font_base - 32);
    glCallLists((GLsizei)strlen(text), GL_UNSIGNED_BYTE, text);
    glPopAttrib();

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_DEPTH_TEST);
}

void si_renderer_draw_fps(int x, int y) {
    char buf[32];
    snprintf(buf, sizeof(buf), "%d FPS", si_timer_get_fps());
    si_renderer_draw_text(buf, x, y, 20, (SiColor){ 0.0f, 0.55f, 0.15f, 1.0f });
}
