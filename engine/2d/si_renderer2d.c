#include "si_renderer2d.h"
#include "../core/si_platform_internal.h"
#include "../resources/si_resources_internal.h"
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static void begin_2d(void) {
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, (double)g_si_plat.width, (double)g_si_plat.height, 0.0, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
}

static void end_2d(void) {
    glDisable(GL_TEXTURE_2D);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_DEPTH_TEST);
}

void si_draw_texture(SiHandle tex, float x, float y, SiColor tint) {
    SiTextureData* t = si_res_get_texture_ptr(tex);
    if (!t || t->gl_id == 0) return;

    float w = (float)t->width;
    float h = (float)t->height;
    begin_2d();
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, t->gl_id);
    glColor4f(tint.r, tint.g, tint.b, tint.a);
    glBegin(GL_QUADS);
        glTexCoord2f(0.0f, 0.0f); glVertex2f(x,     y);
        glTexCoord2f(1.0f, 0.0f); glVertex2f(x + w, y);
        glTexCoord2f(1.0f, 1.0f); glVertex2f(x + w, y + h);
        glTexCoord2f(0.0f, 1.0f); glVertex2f(x,     y + h);
    glEnd();
    glBindTexture(GL_TEXTURE_2D, 0);
    end_2d();
}

void si_draw_texture_ex(SiHandle tex, SiVec2 pos, float rotation, float scale, SiColor tint) {
    SiTextureData* t = si_res_get_texture_ptr(tex);
    if (!t || t->gl_id == 0) return;

    float w = (float)t->width * scale;
    float h = (float)t->height * scale;
    begin_2d();
    glTranslatef(pos.x, pos.y, 0.0f);
    glRotatef(rotation, 0.0f, 0.0f, 1.0f);
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, t->gl_id);
    glColor4f(tint.r, tint.g, tint.b, tint.a);
    glBegin(GL_QUADS);
        glTexCoord2f(0.0f, 0.0f); glVertex2f(0.0f, 0.0f);
        glTexCoord2f(1.0f, 0.0f); glVertex2f(w,    0.0f);
        glTexCoord2f(1.0f, 1.0f); glVertex2f(w,    h);
        glTexCoord2f(0.0f, 1.0f); glVertex2f(0.0f, h);
    glEnd();
    glBindTexture(GL_TEXTURE_2D, 0);
    end_2d();
}

void si_draw_texture_rec(SiHandle tex, float src_x, float src_y, float src_w, float src_h,
                         SiVec2 pos, SiColor tint) {
    SiTextureData* t = si_res_get_texture_ptr(tex);
    if (!t || t->gl_id == 0 || t->width <= 0 || t->height <= 0) return;

    float u0 = src_x / (float)t->width;
    float v0 = src_y / (float)t->height;
    float u1 = (src_x + src_w) / (float)t->width;
    float v1 = (src_y + src_h) / (float)t->height;

    begin_2d();
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, t->gl_id);
    glColor4f(tint.r, tint.g, tint.b, tint.a);
    glBegin(GL_QUADS);
        glTexCoord2f(u0, v0); glVertex2f(pos.x,         pos.y);
        glTexCoord2f(u1, v0); glVertex2f(pos.x + src_w, pos.y);
        glTexCoord2f(u1, v1); glVertex2f(pos.x + src_w, pos.y + src_h);
        glTexCoord2f(u0, v1); glVertex2f(pos.x,         pos.y + src_h);
    glEnd();
    glBindTexture(GL_TEXTURE_2D, 0);
    end_2d();
}

void si_draw_rect(float x, float y, float w, float h, SiColor col) {
    begin_2d();
    glDisable(GL_TEXTURE_2D);
    glColor4f(col.r, col.g, col.b, col.a);
    glBegin(GL_QUADS);
        glVertex2f(x,     y);
        glVertex2f(x + w, y);
        glVertex2f(x + w, y + h);
        glVertex2f(x,     y + h);
    glEnd();
    end_2d();
}

void si_draw_circle(float x, float y, float radius, SiColor col) {
    if (radius <= 0.0f) return;
    begin_2d();
    glDisable(GL_TEXTURE_2D);
    glColor4f(col.r, col.g, col.b, col.a);
    const int segs = 32;
    glBegin(GL_TRIANGLE_FAN);
    glVertex2f(x, y);
    for (int i = 0; i <= segs; i++) {
        float ang = (float)i * (float)(2.0 * M_PI) / (float)segs;
        glVertex2f(x + cosf(ang) * radius, y + sinf(ang) * radius);
    }
    glEnd();
    end_2d();
}
