#include "si_renderer2d.h"
#include "../core/si_platform_internal.h"
#include "../graphics/si_renderer.h"
#include "../resources/si_resources_internal.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define SI_MAX_2D_CMDS 2048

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

static SiDraw2DCmd g_cmd_queue[SI_MAX_2D_CMDS];
static int         g_cmd_count = 0;

static SiVec2      g_cam2d_pos  = { 0.0f, 0.0f };
static float       g_cam2d_zoom = 1.0f;

void si_renderer2d_begin_queue(void) {
    g_cmd_count = 0;
}

void si_camera2d_set(SiVec2 pos, float zoom) {
    g_cam2d_pos = pos;
    g_cam2d_zoom = zoom > 0.05f ? zoom : 0.05f;
}

static SiDraw2DCmd* push_cmd(SiCmd2DType type) {
    if (g_cmd_count >= SI_MAX_2D_CMDS) return NULL;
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
    snprintf(cmd->text, sizeof(cmd->text), "%s", text);
}

void si_renderer2d_flush(void) {
    if (g_cmd_count <= 0) return;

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

    for (int i = 0; i < g_cmd_count; i++) {
        const SiDraw2DCmd* c = &g_cmd_queue[i];
        switch (c->type) {
            case SI_CMD2D_RECT:
                glDisable(GL_TEXTURE_2D);
                glColor4f(c->col.r, c->col.g, c->col.b, c->col.a);
                glBegin(GL_QUADS);
                    glVertex2f(c->x,        c->y);
                    glVertex2f(c->x + c->w, c->y);
                    glVertex2f(c->x + c->w, c->y + c->h);
                    glVertex2f(c->x,        c->y + c->h);
                glEnd();
                break;

            case SI_CMD2D_CIRCLE: {
                if (c->w <= 0.0f) break;
                glDisable(GL_TEXTURE_2D);
                glColor4f(c->col.r, c->col.g, c->col.b, c->col.a);
                const int segs = 28;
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
                glEnable(GL_TEXTURE_2D);
                glBindTexture(GL_TEXTURE_2D, t->gl_id);
                glColor4f(c->col.r, c->col.g, c->col.b, c->col.a);
                glBegin(GL_QUADS);
                    glTexCoord2f(0.0f, 0.0f); glVertex2f(c->x,      c->y);
                    glTexCoord2f(1.0f, 0.0f); glVertex2f(c->x + tw, c->y);
                    glTexCoord2f(1.0f, 1.0f); glVertex2f(c->x + tw, c->y + th);
                    glTexCoord2f(0.0f, 1.0f); glVertex2f(c->x,      c->y + th);
                glEnd();
                glBindTexture(GL_TEXTURE_2D, 0);
                break;
            }

            case SI_CMD2D_TEX_EX: {
                SiTextureData* t = si_res_get_texture_ptr(c->tex);
                if (!t || t->gl_id == 0) break;
                float tw = (float)t->width * c->b, th = (float)t->height * c->b;
                glPushMatrix();
                glTranslatef(c->x, c->y, 0.0f);
                glRotatef(c->a, 0.0f, 0.0f, 1.0f);
                glEnable(GL_TEXTURE_2D);
                glBindTexture(GL_TEXTURE_2D, t->gl_id);
                glColor4f(c->col.r, c->col.g, c->col.b, c->col.a);
                glBegin(GL_QUADS);
                    glTexCoord2f(0.0f, 0.0f); glVertex2f(0.0f, 0.0f);
                    glTexCoord2f(1.0f, 0.0f); glVertex2f(tw,   0.0f);
                    glTexCoord2f(1.0f, 1.0f); glVertex2f(tw,   th);
                    glTexCoord2f(0.0f, 1.0f); glVertex2f(0.0f, th);
                glEnd();
                glBindTexture(GL_TEXTURE_2D, 0);
                glPopMatrix();
                break;
            }

            case SI_CMD2D_TEX_REC: {
                SiTextureData* t = si_res_get_texture_ptr(c->tex);
                if (!t || t->gl_id == 0 || t->width <= 0 || t->height <= 0) break;
                float sw = c->c, sh = c->d;
                float u0, u1, v0, v1;
                if (sw < 0.0f) {
                    /* Negative src_w flips horizontally */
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
                glEnable(GL_TEXTURE_2D);
                glBindTexture(GL_TEXTURE_2D, t->gl_id);
                glColor4f(c->col.r, c->col.g, c->col.b, c->col.a);
                glBegin(GL_QUADS);
                    glTexCoord2f(u0, v0); glVertex2f(c->x,      c->y);
                    glTexCoord2f(u1, v0); glVertex2f(c->x + dw, c->y);
                    glTexCoord2f(u1, v1); glVertex2f(c->x + dw, c->y + dh);
                    glTexCoord2f(u0, v1); glVertex2f(c->x,      c->y + dh);
                glEnd();
                glBindTexture(GL_TEXTURE_2D, 0);
                break;
            }

            case SI_CMD2D_TEXT:
                /* Text renders in screen space */
                glDisable(GL_TEXTURE_2D);
                si_renderer_draw_text(c->text, (int)c->x, (int)c->y, c->font_size, c->col);
                break;
        }
    }

    glDisable(GL_TEXTURE_2D);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_DEPTH_TEST);
    g_cmd_count = 0;
}
