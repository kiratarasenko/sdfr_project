; Векторные операции над пакетами из 8 трёхмерных векторов (AVX2 + FMA).
; Раскладка SoA: x[8], y[8], z[8] подряд, выравнивание 32 байта.
; Соглашение о вызовах System V AMD64.

default rel

section .rodata
align 32
lane_bits: dd 1, 2, 4, 8, 16, 32, 64, 128
one:       dd 1.0

section .text

global vec8_ray_points
global vec8_normalize
global vec8_madd3
global vec8_march_step

; void vec8_ray_points(const float *o, const float *d, const float *t, float *p)
;   p = o + d * t
vec8_ray_points:
    vmovaps     ymm3, [rdx]
    vmovaps     ymm0, [rdi]
    vmovaps     ymm1, [rdi + 32]
    vmovaps     ymm2, [rdi + 64]
    vfmadd231ps ymm0, ymm3, [rsi]
    vfmadd231ps ymm1, ymm3, [rsi + 32]
    vfmadd231ps ymm2, ymm3, [rsi + 64]
    vmovaps     [rcx], ymm0
    vmovaps     [rcx + 32], ymm1
    vmovaps     [rcx + 64], ymm2
    vzeroupper
    ret

; void vec8_normalize(float *v)
;   v = v / |v|   (на месте)
vec8_normalize:
    vmovaps      ymm0, [rdi]
    vmovaps      ymm1, [rdi + 32]
    vmovaps      ymm2, [rdi + 64]
    vmulps       ymm3, ymm0, ymm0
    vfmadd231ps  ymm3, ymm1, ymm1
    vfmadd231ps  ymm3, ymm2, ymm2
    vsqrtps      ymm3, ymm3
    vbroadcastss ymm4, [one]
    vdivps       ymm4, ymm4, ymm3
    vmulps       ymm0, ymm0, ymm4
    vmulps       ymm1, ymm1, ymm4
    vmulps       ymm2, ymm2, ymm4
    vmovaps      [rdi], ymm0
    vmovaps      [rdi + 32], ymm1
    vmovaps      [rdi + 64], ymm2
    vzeroupper
    ret

; void vec8_madd3(float *acc, const float k[3], const float *s)
;   acc.xyz += k.xyz * s
vec8_madd3:
    vmovaps      ymm3, [rdx]
    vbroadcastss ymm4, [rsi]
    vbroadcastss ymm5, [rsi + 4]
    vbroadcastss ymm6, [rsi + 8]
    vmovaps      ymm0, [rdi]
    vmovaps      ymm1, [rdi + 32]
    vmovaps      ymm2, [rdi + 64]
    vfmadd231ps  ymm0, ymm4, ymm3
    vfmadd231ps  ymm1, ymm5, ymm3
    vfmadd231ps  ymm2, ymm6, ymm3
    vmovaps      [rdi], ymm0
    vmovaps      [rdi + 32], ymm1
    vmovaps      [rdi + 64], ymm2
    vzeroupper
    ret

; uint32_t vec8_march_step(float *t, const float *d, uint32_t active,
;                          float eps, float tmax, uint32_t *hit)
;   rdi = t, rsi = d, edx = active, xmm0 = eps, xmm1 = tmax, rcx = hit
;   Для активных лучей: если d < eps*t — попадание (бит в *hit),
;   иначе t += d; если t > tmax — промах. Возвращает новую маску активных.
vec8_march_step:
    vmovaps      ymm2, [rdi]
    vmovaps      ymm3, [rsi]
    vbroadcastss ymm0, xmm0
    vbroadcastss ymm1, xmm1
    vmulps       ymm4, ymm0, ymm2
    vcmpps       ymm5, ymm3, ymm4, 1        ; d < eps*t
    vmovmskps    eax, ymm5
    and          eax, edx                   ; eax = попадания среди активных
    mov          r8d, eax
    not          r8d
    and          r8d, edx                   ; r8d = активные без попаданий

    vaddps       ymm6, ymm2, ymm3           ; t + d
    vmovd        xmm7, r8d
    vpbroadcastd ymm7, xmm7
    vmovdqa      ymm8, [lane_bits]
    vpand        ymm7, ymm7, ymm8
    vpcmpeqd     ymm7, ymm7, ymm8           ; маска дорожек r8d
    vblendvps    ymm2, ymm2, ymm6, ymm7
    vmovaps      [rdi], ymm2

    vcmpps       ymm9, ymm6, ymm1, 14       ; t + d > tmax
    vmovmskps    r9d, ymm9
    and          r9d, r8d                   ; промахи
    or           [rcx], eax
    mov          eax, r9d
    not          eax
    and          eax, r8d
    vzeroupper
    ret

section .note.GNU-stack noalloc noexec nowrite progbits
