#include "si_renderer2d.h"
#include "../core/si_platform_internal.h"
#include "../graphics/si_gl_loader.h"
#include "../graphics/si_renderer.h"
#include "../resources/si_resources_internal.h"
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define SI_MAX_2D_CMDS     16384
#define SI_BATCH_MAX_QUADS 2048
#define SI_BATCH_MAX_VERTS (SI_BATCH_MAX_QUADS * 4)
#define SI_BATCH_MAX_INDS  (SI_BATCH_MAX_QUADS * 6)

typedef enum {
    SI_CMD2D_RECT = 0,
    SI_CMD2D_CIRCLE,
    SI_CMD2D_LINE,
    SI_CMD2D_TEX,
    SI_CMD2D_TEX_EX,
    SI_CMD2D_TEX_REC,
    SI_CMD2D_TEXT
} SiCmd2DType;

typedef struct {
    SiCmd2DType type;
    SiHandle    tex;
    float       x, y, w, h;
    float       a, b;         /* extra floats: rot/scale or src_x/src_y or thickness */
    float       c, d;         /* extra floats: src_w/src_h */
    SiColor     col;
    int         font_size;
    char        text[96];
} SiDraw2DCmd;

/* Interleaved 2D Sprite Batch Vertex (32 bytes, zero malloc) */
typedef struct {
    float x, y;
    float u, v;
    float r, g, b, a;
} SiBatchVertex;

static SiDraw2DCmd   g_cmd_queue[SI_MAX_2D_CMDS];
static int           g_cmd_count = 0;

static SiBatchVertex g_batch_verts[SI_BATCH_MAX_VERTS];
static uint16_t      g_batch_inds[SI_BATCH_MAX_INDS];
static bool          g_batch_init  = false;
static GLuint        g_batch_vbo   = 0;
static GLuint        g_batch_ebo   = 0;
static GLuint        g_batch_tex   = 0;
static int           g_batch_quads = 0;

static SiVec2        g_cam2d_pos  = { 0.0f, 0.0f };
static float         g_cam2d_zoom = 1.0f;

static void ensure_batch_buffers(void) {
    if (g_batch_init) return;
    g_batch_init = true;

    for (uint16_t q = 0; q < SI_BATCH_MAX_QUADS; q++) {
        uint16_t v0 = (uint16_t)(q * 4U);
        size_t   i0 = (size_t)q * 6U;
        g_batch_inds[i0 + 0] = v0 + 0;
        g_batch_inds[i0 + 1] = v0 + 1;
        g_batch_inds[i0 + 2] = v0 + 2;
        g_batch_inds[i0 + 3] = v0 + 2;
        g_batch_inds[i0 + 4] = v0 + 3;
        g_batch_inds[i0 + 5] = v0 + 0;
    }

    if (si_gl_has_vbos() && si_glBufferSubData) {
        si_glGenBuffers(1, &g_batch_vbo);
        si_glBindBuffer(GL_ARRAY_BUFFER, g_batch_vbo);
        si_glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)sizeof(g_batch_verts), nullptr, GL_DYNAMIC_DRAW);

        si_glGenBuffers(1, &g_batch_ebo);
        si_glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g_batch_ebo);
        si_glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)sizeof(g_batch_inds), g_batch_inds, GL_STATIC_DRAW);

        si_glBindBuffer(GL_ARRAY_BUFFER, 0);
        si_glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    }
}

static void flush_sprite_batch(void) {
    if (g_batch_quads <= 0) return;

    if (g_batch_tex != 0) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, g_batch_tex);
    } else {
        glDisable(GL_TEXTURE_2D);
    }

    const GLsizei stride = (GLsizei)sizeof(SiBatchVertex);
    const int vert_count = g_batch_quads * 4;
    const int ind_count  = g_batch_quads * 6;

    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    if (g_batch_tex != 0) {
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    }

    if (g_batch_vbo && g_batch_ebo && si_glBufferSubData) {
        si_glBindBuffer(GL_ARRAY_BUFFER, g_batch_vbo);
        si_glBufferSubData(GL_ARRAY_BUFFER, 0,
                           (GLsizeiptr)((size_t)vert_count * sizeof(SiBatchVertex)),
                           g_batch_verts);
        glVertexPointer(2, GL_FLOAT, stride, (const void*)offsetof(SiBatchVertex, x));
        glColorPointer(4, GL_FLOAT, stride, (const void*)offsetof(SiBatchVertex, r));
        if (g_batch_tex != 0) {
            glTexCoordPointer(2, GL_FLOAT, stride, (const void*)offsetof(SiBatchVertex, u));
        }

        si_glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g_batch_ebo);
        glDrawElements(GL_TRIANGLES, ind_count, GL_UNSIGNED_SHORT, (const void*)0);
        si_glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
        si_glBindBuffer(GL_ARRAY_BUFFER, 0);
    } else {
        glVertexPointer(2, GL_FLOAT, stride, &g_batch_verts[0].x);
        glColorPointer(4, GL_FLOAT, stride, &g_batch_verts[0].r);
        if (g_batch_tex != 0) {
            glTexCoordPointer(2, GL_FLOAT, stride, &g_batch_verts[0].u);
        }
        glDrawElements(GL_TRIANGLES, ind_count, GL_UNSIGNED_SHORT, g_batch_inds);
    }

    if (g_batch_tex != 0) {
        glDisableClientState(GL_TEXTURE_COORD_ARRAY);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    glDisableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);

    g_batch_quads = 0;
}

static void batch_push_quad_pts(GLuint tex_id,
                                float x0, float y0, float u0, float v0,
                                float x1, float y1, float u1, float v1,
                                float x2, float y2, float u2, float v2,
                                float x3, float y3, float u3, float v3,
                                SiColor col) {
    if (g_batch_quads > 0 && (g_batch_tex != tex_id || g_batch_quads >= SI_BATCH_MAX_QUADS)) {
        flush_sprite_batch();
    }
    g_batch_tex = tex_id;
    SiBatchVertex* v = &g_batch_verts[g_batch_quads * 4];
    v[0] = (SiBatchVertex){ x0, y0, u0, v0, col.r, col.g, col.b, col.a };
    v[1] = (SiBatchVertex){ x1, y1, u1, v1, col.r, col.g, col.b, col.a };
    v[2] = (SiBatchVertex){ x2, y2, u2, v2, col.r, col.g, col.b, col.a };
    v[3] = (SiBatchVertex){ x3, y3, u3, v3, col.r, col.g, col.b, col.a };
    g_batch_quads++;
}

void si_renderer2d_begin_queue(void) {
    g_cmd_count = 0;
}

void si_camera2d_set(SiVec2 pos, float zoom) {
    g_cam2d_pos = pos;
    g_cam2d_zoom = zoom > 0.05f ? zoom : 0.05f;
}

static SiDraw2DCmd* push_cmd(SiCmd2DType type) {
    if (g_cmd_count >= SI_MAX_2D_CMDS) return nullptr;
    SiDraw2DCmd* cmd = &g_cmd_queue[g_cmd_count++];
    memset(cmd, 0, sizeof(*cmd));
    cmd->type = type;
    return cmd;
}

void si_draw_texture(SiHandle tex, float x, float y, SiColor tint) {
    SiDraw2DCmd* cmd = push_cmd(SI_CMD2D_TEX);
    if (!cmd) return;
    cmd->tex = tex; cmd->x = x; cmd->y = y; cmd->col = tint;
}

void si_draw_texture_ex(SiHandle tex, SiVec2 pos, float rotation, float scale, SiColor tint) {
    SiDraw2DCmd* cmd = push_cmd(SI_CMD2D_TEX_EX);
    if (!cmd) return;
    cmd->tex = tex; cmd->x = pos.x; cmd->y = pos.y;
    cmd->a = rotation; cmd->b = scale; cmd->col = tint;
}

void si_draw_texture_rec(SiHandle tex, float src_x, float src_y, float src_w, float src_h,
                         SiVec2 pos, SiColor tint) {
    SiDraw2DCmd* cmd = push_cmd(SI_CMD2D_TEX_REC);
    if (!cmd) return;
    cmd->tex = tex; cmd->x = pos.x; cmd->y = pos.y;
    cmd->w = src_w < 0.0f ? -src_w : src_w;
    cmd->h = src_h < 0.0f ? -src_h : src_h;
    cmd->a = src_x; cmd->b = src_y; cmd->c = src_w; cmd->d = src_h;
    cmd->col = tint;
}

void si_draw_texture_pro(SiHandle tex, SiVec2 src_pos, SiVec2 src_size,
                         SiVec2 dst_pos, SiVec2 dst_size, SiColor tint) {
    SiDraw2DCmd* cmd = push_cmd(SI_CMD2D_TEX_REC);
    if (!cmd) return;
    cmd->tex = tex;
    cmd->x = dst_pos.x; cmd->y = dst_pos.y;
    cmd->w = dst_size.x; cmd->h = dst_size.y;
    cmd->a = src_pos.x; cmd->b = src_pos.y;
    cmd->c = src_size.x; cmd->d = src_size.y;
    cmd->col = tint;
}

void si_draw_rect(float x, float y, float w, float h, SiColor col) {
    SiDraw2DCmd* cmd = push_cmd(SI_CMD2D_RECT);
    if (!cmd) return;
    cmd->x = x; cmd->y = y; cmd->w = w; cmd->h = h; cmd->col = col;
}

void si_draw_circle(float x, float y, float radius, SiColor col) {
    SiDraw2DCmd* cmd = push_cmd(SI_CMD2D_CIRCLE);
    if (!cmd) return;
    cmd->x = x; cmd->y = y; cmd->w = radius; cmd->col = col;
}

void si_draw_line_2d(SiVec2 a, SiVec2 b, float thickness, SiColor col) {
    SiDraw2DCmd* cmd = push_cmd(SI_CMD2D_LINE);
    if (!cmd) return;
    cmd->x = a.x; cmd->y = a.y; cmd->w = b.x; cmd->h = b.y;
    cmd->a = thickness > 0.5f ? thickness : 1.0f;
    cmd->col = col;
}

void si_draw_text_2d(const char* text, float x, float y, int font_size, SiColor col) {
    if (!text || !text[0]) return;
    SiDraw2DCmd* cmd = push_cmd(SI_CMD2D_TEXT);
    if (!cmd) return;
    cmd->x = x; cmd->y = y; cmd->font_size = font_size; cmd->col = col;
    snprintf(cmd->text, sizeof(cmd->text), "%.*s", (int)(sizeof(cmd->text) - 1), text);
}

void si_renderer2d_flush(void) {
    if (g_cmd_count <= 0) return;
    ensure_batch_buffers();

    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, (double)g_si_plat.width, (double)g_si_plat.height, 0.0, -1.0, 1.0);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    /* Apply 2D camera transform */
    if (g_cam2d_zoom != 1.0f || g_cam2d_pos.x != 0.0f || g_cam2d_pos.y != 0.0f) {
        glScalef(g_cam2d_zoom, g_cam2d_zoom, 1.0f);
        glTranslatef(-g_cam2d_pos.x, -g_cam2d_pos.y, 0.0f);
    }

    g_batch_quads = 0;
    g_batch_tex   = 0;

    for (int i = 0; i < g_cmd_count; i++) {
        const SiDraw2DCmd* c = &g_cmd_queue[i];
        switch (c->type) {
            case SI_CMD2D_RECT:
                batch_push_quad_pts(0,
                    c->x,        c->y,        0.0f, 0.0f,
                    c->x + c->w, c->y,        0.0f, 0.0f,
                    c->x + c->w, c->y + c->h, 0.0f, 0.0f,
                    c->x,        c->y + c->h, 0.0f, 0.0f,
                    c->col);
                break;

            case SI_CMD2D_CIRCLE: {
                if (c->w <= 0.0f) break;
                flush_sprite_batch();
                glDisable(GL_TEXTURE_2D);
                glColor4f(c->col.r, c->col.g, c->col.b, c->col.a);
                constexpr int segs = 28;
                glBegin(GL_TRIANGLE_FAN);
                glVertex2f(c->x, c->y);
                for (int s = 0; s <= segs; s++) {
                    float ang = (float)s * (float)(2.0 * M_PI) / (float)segs;
                    glVertex2f(c->x + cosf(ang) * c->w, c->y + sinf(ang) * c->w);
                }
                glEnd();
                break;
            }

            case SI_CMD2D_LINE:
                flush_sprite_batch();
                glDisable(GL_TEXTURE_2D);
                glLineWidth(c->a);
                glColor4f(c->col.r, c->col.g, c->col.b, c->col.a);
                glBegin(GL_LINES);
                    glVertex2f(c->x, c->y);
                    glVertex2f(c->w, c->h);
                glEnd();
                glLineWidth(1.0f);
                break;

            case SI_CMD2D_TEX: {
                SiTextureData* t = si_res_get_texture_ptr(c->tex);
                if (!t || t->gl_id == 0) break;
                float tw = (float)t->width, th = (float)t->height;
                batch_push_quad_pts(t->gl_id,
                    c->x,      c->y,      0.0f, 0.0f,
                    c->x + tw, c->y,      1.0f, 0.0f,
                    c->x + tw, c->y + th, 1.0f, 1.0f,
                    c->x,      c->y + th, 0.0f, 1.0f,
                    c->col);
                break;
            }

            case SI_CMD2D_TEX_EX: {
                SiTextureData* t = si_res_get_texture_ptr(c->tex);
                if (!t || t->gl_id == 0) break;
                float tw = (float)t->width * c->b, th = (float)t->height * c->b;
                float rad = c->a * (float)(M_PI / 180.0);
                float cs = cosf(rad), sn = sinf(rad);
                float x0 = c->x, y0 = c->y;
                float x1 = c->x + tw * cs,            y1 = c->y + tw * sn;
                float x2 = c->x + tw * cs - th * sn,  y2 = c->y + tw * sn + th * cs;
                float x3 = c->x - th * sn,            y3 = c->y + th * cs;
                batch_push_quad_pts(t->gl_id,
                    x0, y0, 0.0f, 0.0f,
                    x1, y1, 1.0f, 0.0f,
                    x2, y2, 1.0f, 1.0f,
                    x3, y3, 0.0f, 1.0f,
                    c->col);
                break;
            }

            case SI_CMD2D_TEX_REC: {
                SiTextureData* t = si_res_get_texture_ptr(c->tex);
                if (!t || t->gl_id == 0 || t->width <= 0 || t->height <= 0) break;
                float sw = c->c, sh = c->d;
                float u0, u1, v0, v1;
                if (sw < 0.0f) {
                    u1 = c->a / (float)t->width;
                    u0 = (c->a - sw) / (float)t->width;
                } else {
                    u0 = c->a / (float)t->width;
                    u1 = (c->a + sw) / (float)t->width;
                }
                if (sh < 0.0f) {
                    v1 = c->b / (float)t->height;
                    v0 = (c->b - sh) / (float)t->height;
                } else {
                    v0 = c->b / (float)t->height;
                    v1 = (c->b + sh) / (float)t->height;
                }
                float dw = c->w, dh = c->h;
                batch_push_quad_pts(t->gl_id,
                    c->x,      c->y,      u0, v0,
                    c->x + dw, c->y,      u1, v0,
                    c->x + dw, c->y + dh, u1, v1,
                    c->x,      c->y + dh, u0, v1,
                    c->col);
                break;
            }

            case SI_CMD2D_TEXT:
                flush_sprite_batch();
                glDisable(GL_TEXTURE_2D);
                si_renderer_draw_text(c->text, (int)c->x, (int)c->y, c->font_size, c->col);
                break;
        }
    }

    flush_sprite_batch();
    glDisable(GL_TEXTURE_2D);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_DEPTH_TEST);
    g_cmd_count = 0;
}
