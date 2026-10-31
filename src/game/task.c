/* Task list runners (in-game sub-state 9 calls these every tick). */
#include "game.h"

void __cdecl re_Task_RunPhase10(void)
{
    for (Task *t = (Task *)g_taskList; t; t = t->next)   /* next is read after the callback */
        if ((t->state & 0x10) && (t->state & 0xf) == 1 && t->fn) t->fn(t);
}

void __cdecl re_Task_RunPhase20(void)
{
    for (Task *t = (Task *)g_taskList; t; t = t->next)
        if ((t->state & 0x20) && (t->state & 0xf) == 1 && t->fn) t->fn(t);
    /* free every dead task, rescanning from the head after each free */
    for (;;) {
        Task *t = (Task *)g_taskList;
        while (t && t->state != 2) t = t->next;
        if (!t) return;
        Task_Free((uint8_t *)t);
    }
}
