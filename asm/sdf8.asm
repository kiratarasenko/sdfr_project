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

%define OP_COUNT      16

section .rodata
align 32
abs_mask:     times 8 dd 0x7FFFFFFF
sign_mask:    times 8 dd 0x80000000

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
.op_todo:                                   ; операции с точками — в следующем коммите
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
    dd sdf8_eval.op_todo      - jump_table
    dd sdf8_eval.op_halfspace - jump_table
    dd sdf8_eval.op_union     - jump_table
    dd sdf8_eval.op_intersect - jump_table
    dd sdf8_eval.op_subtract  - jump_table
    dd sdf8_eval.op_todo      - jump_table
    dd sdf8_eval.op_todo      - jump_table
    dd sdf8_eval.op_todo      - jump_table
    dd sdf8_eval.op_todo      - jump_table
    dd sdf8_eval.op_todo      - jump_table
    dd sdf8_eval.op_todo      - jump_table
    dd sdf8_eval.op_todo      - jump_table
    dd sdf8_eval.op_todo      - jump_table
    dd sdf8_eval.op_todo      - jump_table

section .note.GNU-stack noalloc noexec nowrite progbits
