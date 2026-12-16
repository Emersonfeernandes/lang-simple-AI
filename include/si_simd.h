#ifndef SI_SIMD_H
#define SI_SIMD_H

#include "si_common.h"
#include <math.h>

/* ============================================================================
 * Portable 128-bit SIMD Abstraction (SSE / ARM NEON / Pure C11 Scalar Fallback)
 * Zero heap allocations; operates directly on 16-byte aligned SiVec3/SiQuat/SiColor.
 * ============================================================================ */

#if defined(__SSE__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 1)
    #define SI_SIMD_SSE 1
    #include <immintrin.h>
#elif defined(__ARM_NEON) || defined(__aarch64__)
    #define SI_SIMD_NEON 1
    #include <arm_neon.h>
#else
    #define SI_SIMD_SCALAR 1
#endif

static inline const char* si_simd_backend_name(void) {
#if defined(SI_SIMD_SSE)
    return "x86 SSE";
#elif defined(SI_SIMD_NEON)
    return "ARM NEON";
#else
    return "Scalar C11";
#endif
}

/* ============================================================================
 * SiVec3 SIMD Operations (stored as 4x float [x, y, z, 0] aligned to 16 bytes)
 * ============================================================================ */

static inline SiVec3 si_simd_vec3_add(SiVec3 a, SiVec3 b) {
    SiVec3 r;
#if defined(SI_SIMD_SSE)
    __m128 va = _mm_load_ps(&a.x);
    __m128 vb = _mm_load_ps(&b.x);
    _mm_store_ps(&r.x, _mm_add_ps(va, vb));
#elif defined(SI_SIMD_NEON)
    float32x4_t va = vld1q_f32(&a.x);
    float32x4_t vb = vld1q_f32(&b.x);
    vst1q_f32(&r.x, vaddq_f32(va, vb));
#else
    r.x = a.x + b.x;
    r.y = a.y + b.y;
    r.z = a.z + b.z;
#endif
    return r;
}

static inline SiVec3 si_simd_vec3_sub(SiVec3 a, SiVec3 b) {
    SiVec3 r;
#if defined(SI_SIMD_SSE)
    __m128 va = _mm_load_ps(&a.x);
    __m128 vb = _mm_load_ps(&b.x);
    _mm_store_ps(&r.x, _mm_sub_ps(va, vb));
#elif defined(SI_SIMD_NEON)
    float32x4_t va = vld1q_f32(&a.x);
    float32x4_t vb = vld1q_f32(&b.x);
    vst1q_f32(&r.x, vsubq_f32(va, vb));
#else
    r.x = a.x - b.x;
    r.y = a.y - b.y;
    r.z = a.z - b.z;
#endif
    return r;
}

static inline SiVec3 si_simd_vec3_scale(SiVec3 v, float s) {
    SiVec3 r;
#if defined(SI_SIMD_SSE)
    __m128 vv = _mm_load_ps(&v.x);
    __m128 vs = _mm_set1_ps(s);
    _mm_store_ps(&r.x, _mm_mul_ps(vv, vs));
#elif defined(SI_SIMD_NEON)
    float32x4_t vv = vld1q_f32(&v.x);
    vst1q_f32(&r.x, vmulq_n_f32(vv, s));
#else
    r.x = v.x * s;
    r.y = v.y * s;
    r.z = v.z * s;
#endif
    return r;
}

static inline float si_simd_vec3_dot(SiVec3 a, SiVec3 b) {
#if defined(SI_SIMD_SSE)
    #if defined(__SSE4_1__)
        __m128 va = _mm_load_ps(&a.x);
        __m128 vb = _mm_load_ps(&b.x);
        return _mm_cvtss_f32(_mm_dp_ps(va, vb, 0x71));
    #else
        __m128 va = _mm_load_ps(&a.x);
        __m128 vb = _mm_load_ps(&b.x);
        __m128 mul = _mm_mul_ps(va, vb);
        /* Zero out lane 3 (_pad) and sum lanes 0+1+2 */
        __m128 shuf1 = _mm_shuffle_ps(mul, mul, _MM_SHUFFLE(1, 1, 1, 1));
        __m128 shuf2 = _mm_shuffle_ps(mul, mul, _MM_SHUFFLE(2, 2, 2, 2));
        __m128 sum   = _mm_add_ss(_mm_add_ss(mul, shuf1), shuf2);
        return _mm_cvtss_f32(sum);
    #endif
#elif defined(SI_SIMD_NEON)
    float32x4_t va = vld1q_f32(&a.x);
    float32x4_t vb = vld1q_f32(&b.x);
    float32x4_t mul = vmulq_f32(va, vb);
    return vgetq_lane_f32(mul, 0) + vgetq_lane_f32(mul, 1) + vgetq_lane_f32(mul, 2);
#else
    return a.x * b.x + a.y * b.y + a.z * b.z;
#endif
}

static inline SiVec3 si_simd_vec3_cross(SiVec3 a, SiVec3 b) {
    SiVec3 r;
#if defined(SI_SIMD_SSE)
    __m128 va = _mm_load_ps(&a.x);
    __m128 vb = _mm_load_ps(&b.x);
    __m128 a_yzx = _mm_shuffle_ps(va, va, _MM_SHUFFLE(3, 0, 2, 1));
    __m128 b_zxy = _mm_shuffle_ps(vb, vb, _MM_SHUFFLE(3, 1, 0, 2));
    __m128 a_zxy = _mm_shuffle_ps(va, va, _MM_SHUFFLE(3, 1, 0, 2));
    __m128 b_yzx = _mm_shuffle_ps(vb, vb, _MM_SHUFFLE(3, 0, 2, 1));
    __m128 res   = _mm_sub_ps(_mm_mul_ps(a_yzx, b_zxy), _mm_mul_ps(a_zxy, b_yzx));
    _mm_store_ps(&r.x, res);
#else
    r.x = a.y * b.z - a.z * b.y;
    r.y = a.z * b.x - a.x * b.z;
    r.z = a.x * b.y - a.y * b.x;
#endif
    return r;
}

static inline SiVec3 si_simd_vec3_lerp(SiVec3 a, SiVec3 b, float t) {
    SiVec3 r;
#if defined(SI_SIMD_SSE)
    __m128 va = _mm_load_ps(&a.x);
    __m128 vb = _mm_load_ps(&b.x);
    __m128 vt = _mm_set1_ps(t);
    __m128 res = _mm_add_ps(va, _mm_mul_ps(_mm_sub_ps(vb, va), vt));
    _mm_store_ps(&r.x, res);
#elif defined(SI_SIMD_NEON)
    float32x4_t va = vld1q_f32(&a.x);
    float32x4_t vb = vld1q_f32(&b.x);
    vst1q_f32(&r.x, vmlaq_n_f32(va, vsubq_f32(vb, va), t));
#else
    r.x = a.x + (b.x - a.x) * t;
    r.y = a.y + (b.y - a.y) * t;
    r.z = a.z + (b.z - a.z) * t;
#endif
    return r;
}

static inline float si_simd_vec3_length(SiVec3 v) {
    return sqrtf(si_simd_vec3_dot(v, v));
}

static inline float si_simd_vec3_distance(SiVec3 a, SiVec3 b) {
    return si_simd_vec3_length(si_simd_vec3_sub(a, b));
}

static inline SiVec3 si_simd_vec3_normalize(SiVec3 v) {
    float len = si_simd_vec3_length(v);
    if (len < 1e-6f) {
        SiVec3 z = { 0.0f, 0.0f, 0.0f };
        return z;
    }
    return si_simd_vec3_scale(v, 1.0f / len);
}

/* ============================================================================
 * SiQuat & SiColor SIMD Operations (4x float = 128-bit aligned)
 * ============================================================================ */

static inline SiQuat si_simd_quat_norm(SiQuat q) {
    SiQuat r;
#if defined(SI_SIMD_SSE)
    __m128 vq = _mm_load_ps(&q.x);
    __m128 sq = _mm_mul_ps(vq, vq);
    __m128 sh1 = _mm_shuffle_ps(sq, sq, _MM_SHUFFLE(2, 3, 0, 1));
    __m128 s1  = _mm_add_ps(sq, sh1);
    __m128 sh2 = _mm_shuffle_ps(s1, s1, _MM_SHUFFLE(1, 0, 3, 2));
    __m128 len2 = _mm_add_ps(s1, sh2);
    float l2 = _mm_cvtss_f32(len2);
    if (l2 < 1e-12f) {
        SiQuat id = { 0.0f, 0.0f, 0.0f, 1.0f };
        return id;
    }
    __m128 inv = _mm_set1_ps(1.0f / sqrtf(l2));
    _mm_store_ps(&r.x, _mm_mul_ps(vq, inv));
#elif defined(SI_SIMD_NEON)
    float32x4_t vq = vld1q_f32(&q.x);
    float32x4_t sq = vmulq_f32(vq, vq);
    float l2 = vgetq_lane_f32(sq, 0) + vgetq_lane_f32(sq, 1) +
               vgetq_lane_f32(sq, 2) + vgetq_lane_f32(sq, 3);
    if (l2 < 1e-12f) {
        SiQuat id = { 0.0f, 0.0f, 0.0f, 1.0f };
        return id;
    }
    vst1q_f32(&r.x, vmulq_n_f32(vq, 1.0f / sqrtf(l2)));
#else
    float len = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (len < 1e-6f) {
        SiQuat id = { 0.0f, 0.0f, 0.0f, 1.0f };
        return id;
    }
    float inv = 1.0f / len;
    r.x = q.x * inv; r.y = q.y * inv; r.z = q.z * inv; r.w = q.w * inv;
#endif
    return r;
}

static inline SiQuat si_simd_quat_mul(SiQuat a, SiQuat b) {
    SiQuat r;
#if defined(SI_SIMD_SSE)
    __m128 va = _mm_load_ps(&a.x);
    __m128 vb = _mm_load_ps(&b.x);

    __m128 aw = _mm_shuffle_ps(va, va, _MM_SHUFFLE(3, 3, 3, 3));
    __m128 ax = _mm_shuffle_ps(va, va, _MM_SHUFFLE(0, 0, 0, 0));
    __m128 ay = _mm_shuffle_ps(va, va, _MM_SHUFFLE(1, 1, 1, 1));
    __m128 az = _mm_shuffle_ps(va, va, _MM_SHUFFLE(2, 2, 2, 2));

    __m128 b_wzyx = _mm_shuffle_ps(vb, vb, _MM_SHUFFLE(0, 1, 2, 3));
    __m128 b_zwxy = _mm_shuffle_ps(vb, vb, _MM_SHUFFLE(1, 0, 3, 2));
    __m128 b_yxwz = _mm_shuffle_ps(vb, vb, _MM_SHUFFLE(2, 3, 0, 1));

    const __m128 s1 = _mm_set_ps(-1.0f,  1.0f, -1.0f,  1.0f);
    const __m128 s2 = _mm_set_ps(-1.0f, -1.0f,  1.0f,  1.0f);
    const __m128 s3 = _mm_set_ps(-1.0f,  1.0f,  1.0f, -1.0f);

    __m128 res = _mm_mul_ps(aw, vb);
    res = _mm_add_ps(res, _mm_mul_ps(_mm_mul_ps(ax, b_wzyx), s1));
    res = _mm_add_ps(res, _mm_mul_ps(_mm_mul_ps(ay, b_zwxy), s2));
    res = _mm_add_ps(res, _mm_mul_ps(_mm_mul_ps(az, b_yxwz), s3));
    _mm_store_ps(&r.x, res);
#else
    r.x = a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y;
    r.y = a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x;
    r.z = a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w;
    r.w = a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z;
#endif
    return r;
}

static inline SiVec3 si_simd_quat_rotate_vec3(SiQuat q, SiVec3 v) {
    SiVec3 u = { q.x, q.y, q.z };
    SiVec3 t = si_simd_vec3_scale(si_simd_vec3_cross(u, v), 2.0f);
    SiVec3 c = si_simd_vec3_cross(u, t);
    return si_simd_vec3_add(si_simd_vec3_add(v, si_simd_vec3_scale(t, q.w)), c);
}

static inline SiColor si_simd_color_lerp(SiColor a, SiColor b, float t) {
    SiColor r;
#if defined(SI_SIMD_SSE)
    __m128 va = _mm_load_ps(&a.r);
    __m128 vb = _mm_load_ps(&b.r);
    __m128 vt = _mm_set1_ps(t);
    _mm_store_ps(&r.r, _mm_add_ps(va, _mm_mul_ps(_mm_sub_ps(vb, va), vt)));
#elif defined(SI_SIMD_NEON)
    float32x4_t va = vld1q_f32(&a.r);
    float32x4_t vb = vld1q_f32(&b.r);
    vst1q_f32(&r.r, vmlaq_n_f32(va, vsubq_f32(vb, va), t));
#else
    r.r = a.r + (b.r - a.r) * t;
    r.g = a.g + (b.g - a.g) * t;
    r.b = a.b + (b.b - a.b) * t;
    r.a = a.a + (b.a - a.a) * t;
#endif
    return r;
}

#endif /* SI_SIMD_H */
