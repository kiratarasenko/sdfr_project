; Интерпретатор SDF-программы для пакета из 8 точек (AVX2 + FMA).
; Тот же байткод, что исполняет скалярный sdf_eval (src/sdf/sdf_prog.c).
;
; void sdf8_eval(const SdfInstr *code, uint32_t count, const Vec8x3 *p, float *out)
;   rdi = code, esi = count, rdx = p (x[8], y[8], z[8]), rcx = out[8]
;
; Регистры во время работы:
;   ymm0/ymm1/ymm2 — текущие координаты x/y/z восьми точек
;   ymm13 — маска знака, ymm14 — нули, ymm15 — маска модуля
;   r8  — вершина стека расстояний (по 32 байта на значение)
;   r9  — вершина стека точек (по 96 байт на точку)
;   r10 — конец программы, r11 — адрес таблицы переходов

default rel

%define INSTR_SIZE    32
%define DSTACK_BYTES  (32 * 32)
%define PSTACK_BYTES  (8 * 96)

%define OP_COUNT      17

section .rodata
align 32
abs_mask:     times 8 dd 0x7FFFFFFF
sign_mask:    times 8 dd 0x80000000
half:         dd 0.5
bound_margin: dd 1.0

section .text
global sdf8_eval

%macro PUSHD 1
    vmovaps [r8], %1
    add     r8, 32
%endmacro

%macro NEXT 0
    add     rdi, INSTR_SIZE
    jmp     .dispatch
%endmacro

; Расстояние до параллелепипеда (центр a[0..2], полуразмеры a[3..5]) -> ymm6
%macro BOX_DIST 0
    vbroadcastss ymm3, [rdi + 8]
    vbroadcastss ymm4, [rdi + 12]
    vbroadcastss ymm5, [rdi + 16]
    vsubps       ymm3, ymm0, ymm3
    vsubps       ymm4, ymm1, ymm4
    vsubps       ymm5, ymm2, ymm5
    vandps       ymm3, ymm3, ymm15
    vandps       ymm4, ymm4, ymm15
    vandps       ymm5, ymm5, ymm15
    vbroadcastss ymm6, [rdi + 20]
    vsubps       ymm3, ymm3, ymm6
    vbroadcastss ymm6, [rdi + 24]
    vsubps       ymm4, ymm4, ymm6
    vbroadcastss ymm6, [rdi + 28]
    vsubps       ymm5, ymm5, ymm6
    vmaxps       ymm6, ymm3, ymm14
    vmaxps       ymm7, ymm4, ymm14
    vmaxps       ymm8, ymm5, ymm14
    vmulps       ymm6, ymm6, ymm6
    vfmadd231ps  ymm6, ymm7, ymm7
    vfmadd231ps  ymm6, ymm8, ymm8
    vsqrtps      ymm6, ymm6
    vmaxps       ymm7, ymm4, ymm5
    vmaxps       ymm7, ymm3, ymm7
    vminps       ymm7, ymm7, ymm14
    vaddps       ymm6, ymm6, ymm7
%endmacro

; Ограниченное повторение по оси %1: x -= s * clamp(floor(x/s + 0.5), lo, hi)
%macro REPEAT_AXIS 1
    vbroadcastss ymm3, [rdi + 8]
    vdivps       ymm4, %1, ymm3
    vbroadcastss ymm5, [half]
    vaddps       ymm4, ymm4, ymm5
    vroundps     ymm4, ymm4, 9
    vbroadcastss ymm5, [rdi + 12]
    vmaxps       ymm4, ymm4, ymm5
    vbroadcastss ymm5, [rdi + 16]
    vminps       ymm4, ymm4, ymm5
    vfnmadd231ps %1, ymm3, ymm4
%endmacro

sdf8_eval:
    push    rbp
    mov     rbp, rsp
    sub     rsp, DSTACK_BYTES + PSTACK_BYTES
    and     rsp, -32
    mov     r8, rsp
    lea     r9, [rsp + DSTACK_BYTES]
    mov     r10d, esi
    shl     r10, 5
    add     r10, rdi
    lea     r11, [jump_table]

    vmovaps ymm0, [rdx]
    vmovaps ymm1, [rdx + 32]
    vmovaps ymm2, [rdx + 64]
    vmovaps ymm15, [abs_mask]
    vmovaps ymm13, [sign_mask]
    vxorps  ymm14, ymm14, ymm14

.dispatch:
    cmp     rdi, r10
    jae     .done
    mov     eax, [rdi]
    cmp     eax, OP_COUNT
    jae     .op_skip
    movsxd  rax, dword [r11 + rax * 4]
    add     rax, r11
    jmp     rax

.op_skip:
    NEXT

.op_box:
    BOX_DIST
    PUSHD   ymm6
    NEXT

.op_sphere:
    vbroadcastss ymm3, [rdi + 8]
    vbroadcastss ymm4, [rdi + 12]
    vbroadcastss ymm5, [rdi + 16]
    vsubps       ymm3, ymm0, ymm3
    vsubps       ymm4, ymm1, ymm4
    vsubps       ymm5, ymm2, ymm5
    vmulps       ymm6, ymm3, ymm3
    vfmadd231ps  ymm6, ymm4, ymm4
    vfmadd231ps  ymm6, ymm5, ymm5
    vsqrtps      ymm6, ymm6
    vbroadcastss ymm7, [rdi + 20]
    vsubps       ymm6, ymm6, ymm7
    PUSHD        ymm6
    NEXT

.op_cyl_y:
    vbroadcastss ymm3, [rdi + 8]
    vbroadcastss ymm4, [rdi + 12]
    vbroadcastss ymm5, [rdi + 16]
    vsubps       ymm3, ymm0, ymm3            ; dx
    vsubps       ymm4, ymm1, ymm4
    vandps       ymm4, ymm4, ymm15           ; |dy|
    vsubps       ymm5, ymm2, ymm5            ; dz
    vmulps       ymm6, ymm3, ymm3
    vfmadd231ps  ymm6, ymm5, ymm5
    vsqrtps      ymm6, ymm6
    vbroadcastss ymm7, [rdi + 20]
    vsubps       ymm6, ymm6, ymm7            ; rad = |dxz| - r
    vbroadcastss ymm7, [rdi + 24]
    vsubps       ymm4, ymm4, ymm7            ; dy = |dy| - h
    vmaxps       ymm7, ymm6, ymm4
    vminps       ymm7, ymm7, ymm14           ; inside
    vmaxps       ymm8, ymm6, ymm14
    vmaxps       ymm9, ymm4, ymm14
    vmulps       ymm8, ymm8, ymm8
    vfmadd231ps  ymm8, ymm9, ymm9
    vsqrtps      ymm8, ymm8                  ; outside
    vaddps       ymm6, ymm7, ymm8
    PUSHD        ymm6
    NEXT

.op_halfspace:
    vbroadcastss ymm3, [rdi + 8]
    vbroadcastss ymm4, [rdi + 12]
    vbroadcastss ymm5, [rdi + 16]
    vmulps       ymm6, ymm0, ymm3
    vfmadd231ps  ymm6, ymm1, ymm4
    vfmadd231ps  ymm6, ymm2, ymm5
    vbroadcastss ymm7, [rdi + 20]
    vsubps       ymm6, ymm6, ymm7
    PUSHD        ymm6
    NEXT

.op_union:
    sub     r8, 32
    vmovaps ymm4, [r8]
    vmovaps ymm3, [r8 - 32]
    vminps  ymm3, ymm3, ymm4
    vmovaps [r8 - 32], ymm3
    NEXT

.op_intersect:
    sub     r8, 32
    vmovaps ymm4, [r8]
    vmovaps ymm3, [r8 - 32]
    vmaxps  ymm3, ymm3, ymm4
    vmovaps [r8 - 32], ymm3
    NEXT

.op_subtract:
    sub     r8, 32
    vxorps  ymm4, ymm13, [r8]               ; -b
    vmovaps ymm3, [r8 - 32]
    vmaxps  ymm3, ymm3, ymm4
    vmovaps [r8 - 32], ymm3
    NEXT

.op_push_p:
    vmovaps [r9], ymm0
    vmovaps [r9 + 32], ymm1
    vmovaps [r9 + 64], ymm2
    add     r9, 96
    NEXT

.op_pop_p:
    sub     r9, 96
    vmovaps ymm0, [r9]
    vmovaps ymm1, [r9 + 32]
    vmovaps ymm2, [r9 + 64]
    NEXT

.op_translate:
    vbroadcastss ymm3, [rdi + 8]
    vbroadcastss ymm4, [rdi + 12]
    vbroadcastss ymm5, [rdi + 16]
    vsubps       ymm0, ymm0, ymm3
    vsubps       ymm1, ymm1, ymm4
    vsubps       ymm2, ymm2, ymm5
    NEXT

.op_mirror_x:
    vandps  ymm0, ymm0, ymm15
    NEXT

.op_mirror_y:
    vandps  ymm1, ymm1, ymm15
    NEXT

.op_mirror_z:
    vandps  ymm2, ymm2, ymm15
    NEXT

.op_repeat_x:
    REPEAT_AXIS ymm0
    NEXT

.op_repeat_y:
    REPEAT_AXIS ymm1
    NEXT

.op_repeat_z:
    REPEAT_AXIS ymm2
    NEXT

; BOUND: если все 8 точек дальше bound_margin от ограничивающего
; параллелепипеда, кладём это расстояние и пропускаем блок из a.mat инструкций.
.op_bound:
    BOX_DIST
    vbroadcastss ymm7, [bound_margin]
    vcmpps       ymm8, ymm6, ymm7, 14
    vmovmskps    eax, ymm8
    cmp          eax, 0xFF
    jne          .bound_enter
    PUSHD        ymm6
    mov          eax, [rdi + 4]
    shl          rax, 5
    add          rdi, rax
.bound_enter:
    NEXT

.done:
    vmovaps ymm3, [r8 - 32]
    vmovaps [rcx], ymm3
    mov     rsp, rbp
    pop     rbp
    vzeroupper
    ret

; Таблица переходов: смещения обработчиков относительно начала таблицы.
; Порядок обязан совпадать с enum SdfOp в src/sdf/sdf_prog.h.
align 4
jump_table:
    dd sdf8_eval.op_box       - jump_table
    dd sdf8_eval.op_sphere    - jump_table
    dd sdf8_eval.op_cyl_y     - jump_table
    dd sdf8_eval.op_halfspace - jump_table
    dd sdf8_eval.op_union     - jump_table
    dd sdf8_eval.op_intersect - jump_table
    dd sdf8_eval.op_subtract  - jump_table
    dd sdf8_eval.op_push_p    - jump_table
    dd sdf8_eval.op_pop_p     - jump_table
    dd sdf8_eval.op_translate - jump_table
    dd sdf8_eval.op_mirror_x  - jump_table
    dd sdf8_eval.op_mirror_y  - jump_table
    dd sdf8_eval.op_mirror_z  - jump_table
    dd sdf8_eval.op_repeat_x  - jump_table
    dd sdf8_eval.op_repeat_y  - jump_table
    dd sdf8_eval.op_repeat_z  - jump_table
    dd sdf8_eval.op_bound     - jump_table

section .note.GNU-stack noalloc noexec nowrite progbits
