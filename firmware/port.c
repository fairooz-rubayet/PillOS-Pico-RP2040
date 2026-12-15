/*
 * PillOS Cortex-M3 port - the assembly-flavoured half of the kernel
 *
 * Context switch strategy (the classic minimal Cortex-M pattern):
 *   - tasks run on PSP (Thread mode, CONTROL.SPSEL=1)
 *   - hardware exception entry pushes r0-r3, r12, lr, pc, xPSR on PSP
 *   - PendSV additionally saves r4-r11 (stmdb) and stores PSP in the
 *     outgoing task's TCB (sp is TCB word 0)
 *   - kernel_pick_next() (C) chooses the next task
 *   - PendSV restores r4-r11 (ldmia), loads PSP, and `bx lr` performs
 *     the exception return that pops the hardware frame
 *   - SysTick (also lowest priority) pends PendSV when a quantum ends
 *
 * The very first switch is special: the boot context runs on MSP and
 * PSP is meaningless, so g_first_switch makes PendSV skip the save.
 */
#include "port.h"
#include "config.h"
#include "rp2040_regs.h"

void port_systick_init(uint32_t tick_hz, uint32_t core_hz)
{
    uint32_t reload = (core_hz / tick_hz) - 1u;
    SYSTICK->LOAD = reload & 0xFFFFFFu;
    SYSTICK->VAL = 0;
    SYSTICK->CTRL = SYSTICK_CTRL_CLKSOURCE |
                    SYSTICK_CTRL_TICKINT |
                    SYSTICK_CTRL_ENABLE;
}

void port_pend_switch(void)
{
    SCB->ICSR |= SCB_ICSR_PENDSVSET;
}

uint32_t port_irq_lock(void)
{
    uint32_t primask;
    __asm volatile("mrs %0, primask" : "=r"(primask));
    __asm volatile("cpsid i");
    return primask;
}

void port_irq_unlock(uint32_t primask)
{
    __asm volatile("msr primask, %0" ::"r"(primask));
}

void SysTick_Handler(void)
{
    kernel_on_tick();
}

/*
 * PendSV: the context switch (Cortex-M0+ / ARMv6-M flavour).
 *
 * ARMv6-M has no 32-bit STMDB/LDMIA encodings, so r4-r11 are saved and
 * restored with explicit sub/str/ldr sequences (high registers go via a
 * low scratch register: Thumb-1 STR/LDR only encode r0-r7). Same stack
 * layout as the M3/M4 port: sp -> [r4..r11 | hw frame]. The EXC_RETURN
 * in lr is stashed on the handler stack (MSP) across the pick call and
 * used via bx r0 on exit; the first-switch path synthesizes
 * 0xFFFFFFFD with mvns (~2) instead of a literal load to lr.
 */
__attribute__((naked)) void PendSV_Handler(void)
{
    __asm volatile(
        ".syntax unified\n"
        ".cpu cortex-m0plus\n"
        ".thumb\n"
        /* save EXC_RETURN (lr) on handler stack */
        "sub sp, #4\n"
        "mov r2, lr\n"
        "str r2, [sp]\n"
        "ldr r1, =g_first_switch\n"
        "ldr r1, [r1]\n"
        "cmp r1, #0\n"
        "beq .L_pill_save\n"
        /* First switch: boot context is on MSP, PSP is invalid. */
        "ldr r1, =g_first_switch\n"
        "movs r2, #0\n"
        "str r2, [r1]\n"                 /* subsequent switches save PSP */
        "bl kernel_pick_next\n"          /* r0 = new TCB*             */
        "ldr r0, [r0]\n"                 /* r0 = new task sp          */
        "ldr r4, [r0, #0]\n"
        "ldr r5, [r0, #4]\n"
        "ldr r6, [r0, #8]\n"
        "ldr r7, [r0, #12]\n"
        "ldr r1, [r0, #16]\n"
        "mov r8, r1\n"
        "ldr r1, [r0, #20]\n"
        "mov r9, r1\n"
        "ldr r1, [r0, #24]\n"
        "mov r10, r1\n"
        "ldr r1, [r0, #28]\n"
        "mov r11, r1\n"
        "adds r0, #32\n"
        "msr PSP, r0\n"
        "movs r0, #2\n"                  /* CONTROL.SPSEL: use PSP    */
        "msr CONTROL, r0\n"
        "add sp, #4\n"               /* drop stashed boot lr      */
        "movs r0, #3\n"
        "negs r0, r0\n"                  /* r0 = 0xFFFFFFFD (EXC_RETURN) */
        "bx r0\n"                        /* force return to Thread/PSP */
        ".L_pill_save:\n"
        "mrs r0, PSP\n"
        /* store r11..r4 (mov through r1 scratch), sp ends at r4 slot */
        "subs r0, #4\n"
        "mov r1, r11\n"
        "str r1, [r0]\n"
        "subs r0, #4\n"
        "mov r1, r10\n"
        "str r1, [r0]\n"
        "subs r0, #4\n"
        "mov r1, r9\n"
        "str r1, [r0]\n"
        "subs r0, #4\n"
        "mov r1, r8\n"
        "str r1, [r0]\n"
        "subs r0, #4\n"
        "str r7, [r0]\n"
        "subs r0, #4\n"
        "str r6, [r0]\n"
        "subs r0, #4\n"
        "str r5, [r0]\n"
        "subs r0, #4\n"
        "str r4, [r0]\n"
        "ldr r1, =g_kernel_current\n"
        "ldr r1, [r1]\n"                 /* r1 = outgoing TCB*        */
        "str r0, [r1]\n"                 /* TCB->sp = PSP (word 0)    */
        "bl kernel_pick_next\n"          /* r0 = new TCB*             */
        "ldr r0, [r0]\n"                 /* r0 = new task sp          */
        "ldr r4, [r0, #0]\n"
        "ldr r5, [r0, #4]\n"
        "ldr r6, [r0, #8]\n"
        "ldr r7, [r0, #12]\n"
        "ldr r1, [r0, #16]\n"
        "mov r8, r1\n"
        "ldr r1, [r0, #20]\n"
        "mov r9, r1\n"
        "ldr r1, [r0, #24]\n"
        "mov r10, r1\n"
        "ldr r1, [r0, #28]\n"
        "mov r11, r1\n"
        "adds r0, #32\n"
        "msr PSP, r0\n"
        "movs r0, #2\n"                  /* CONTROL.SPSEL: use PSP    */
        "msr CONTROL, r0\n"
        "ldr r0, [sp]\n"                 /* EXC_RETURN                */
        "add sp, #4\n"
        "bx r0\n"
        :
        :
        : "memory");
}
