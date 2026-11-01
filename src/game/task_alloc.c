/* Task / event-RAM allocator (0x4265f0-0x426a40).
 *
 * Saturn-style fixed memory: 0x1000 bytes of "event RAM" hold task bodies, and a pool of 64
 * sixteen-byte headers (EvNode) describes them.  g_taskList links all headers in address order,
 * free ones (state 0) included; Event_Alloc does a first-fit over that list, Task_Free coalesces
 * neighbours, and EvList_Compact slides live bodies down to close holes.
 * The original keeps the used-byte counter and some sizes in 16-bit fields and does 16-bit
 * arithmetic on them; that is reproduced because the state hash covers every byte. */
#include "sys.h"

#define TASKLIST ((EvNode *)g_taskList)
#define TAILNODE ((EvNode *)g_taskTail)

/* Reset event RAM bookkeeping and chain the 64 pool headers into the free list. */
void __cdecl re_Task_InitPools(void)
{
    EvNode *pool = (EvNode *)g_nodePool;
    SYS_COV();
    g_eventRamUsed = 0;
    g_taskUnk4db988 = 0;
    g_taskList = NULL;
    g_taskTail = NULL;
    g_nodeFreeTail = (uint8_t *)&pool[EV_NODE_COUNT - 1];
    g_nodeFreeHead = (uint8_t *)&pool[0];
    for (uint16_t i = 0; i < EV_NODE_COUNT; i++) {
        pool[i].state = 0;
        pool[i].id = 0xff;
        pool[i].size = 0;
        pool[i].data = NULL;
        pool[i].fn = NULL;
        pool[i].next = (i == EV_NODE_COUNT - 1) ? NULL : &pool[i + 1];
    }
}

/* Take a header off the free list.  The original spins forever when the pool is empty. */
uint8_t *__cdecl re_EvNode_Pop(void)
{
    EvNode *n = (EvNode *)g_nodeFreeHead;
    SYS_COV();
    if (n == NULL) for (;;) {}
    g_nodeFreeHead = (uint8_t *)n->next;
    n->next = NULL;
    if (g_nodeFreeHead == NULL) g_nodeFreeTail = NULL;
    return (uint8_t *)n;
}

/* Clear a header and append it to the free list.  Returns 0. */
int __cdecl re_EvNode_Push(uint8_t *node)
{
    EvNode *n = (EvNode *)node;
    SYS_COV();
    n->size = 0;
    n->state = 0;
    n->data = NULL;
    n->fn = NULL;
    n->id = 0xff;
    n->next = NULL;
    if (g_nodeFreeTail == NULL) {
        g_nodeFreeHead = node;
        g_nodeFreeTail = node;
        return 0;
    }
    ((EvNode *)g_nodeFreeTail)->next = n;
    g_nodeFreeTail = node;
    return 0;
}

/* Append a header at the end of the task list. */
void __cdecl re_EvList_Append(uint8_t *node)
{
    SYS_COV();
    if (g_taskList == NULL) {
        g_taskList = node;
        g_taskTail = node;
        return;
    }
    TAILNODE->next = (EvNode *)node;
    g_taskTail = node;
}

/* Insert a free header describing the last `leftover` bytes of node's block after node.
 * (g_taskTail is not updated even if node was the tail; the original doesn't either.) */
void __cdecl re_EvNode_SplitAfter(uint8_t *node, uint32_t leftover)
{
    EvNode *n = (EvNode *)EvNode_Pop();
    EvNode *at = (EvNode *)node;
    SYS_COV();
    n->state = 0;
    n->id = 0xff;
    n->size = (uint16_t)leftover;
    n->data = at->data + at->size;
    n->fn = NULL;
    n->next = at->next;
    at->next = n;
}

/* Allocate a task header with `size` bytes (rounded up to 4) of event RAM.  State is set to 0x21
 * (live, phase 20).  Reuses the first free block that fits (splitting off the remainder),
 * otherwise appends at the end of event RAM, compacting first if the tail has no room. */
uint8_t *__cdecl re_Event_Alloc(uint32_t size)
{
    SYS_COV();
    int32_t bytes = ((int32_t)((size & 0xffff) + 3) >> 2) * 4;
    uint16_t bytes16 = (uint16_t)bytes;
    int32_t need = (int32_t)g_eventRamUsed + bytes16;
    if (need > EV_RAM_SIZE) {
        Dbg_PrintStr(0xf, 0xe, "EVENT RAM OVER");
        for (;;) {}
    }
    uint16_t leftover = 0;
    EvNode *n;
    for (n = TASKLIST; n; n = n->next) {
        if (n->state == 0 && n->size >= bytes16) {
            leftover = (uint16_t)(n->size - bytes16);
            break;
        }
    }
    g_eventRamUsed = (uint16_t)(g_eventRamUsed + bytes16);
    if (n != NULL) {                      /* reuse a free block */
        n->state = 0x21;
        n->id = 0xff;
        n->size = bytes16;
        n->fn = NULL;
        if (leftover != 0) EvNode_SplitAfter((uint8_t *)n, leftover);
        return (uint8_t *)n;
    }
    if (g_taskTail != NULL) {             /* room left behind the last block? */
        int32_t room = (int32_t)(uintptr_t)g_eventRam - TAILNODE->size - (int32_t)(uintptr_t)TAILNODE->data + EV_RAM_SIZE;
        if (room < (int32_t)bytes16) EvList_Compact();
    }
    n = (EvNode *)EvNode_Pop();
    n->state = 0x21;
    n->id = 0xff;
    n->size = bytes16;
    n->data = (g_taskTail == NULL) ? g_eventRam : TAILNODE->data + TAILNODE->size;
    n->fn = NULL;
    n->next = NULL;
    EvList_Append((uint8_t *)n);
    return (uint8_t *)n;
}

/* Free a task: mark its block free, merge with a free predecessor and/or successor, and if it
 * ends up as the last header drop it from the list.  Spins if the task is not in the list. */
void __cdecl re_Task_Free(uint8_t *task)
{
    EvNode *prev2 = NULL, *prev = NULL, *n;
    SYS_COV();
    for (n = TASKLIST; n != NULL && n != (EvNode *)task; n = n->next) {
        prev2 = prev;
        prev = n;
    }
    if (n == NULL) for (;;) {}
    n->state = 0;
    g_eventRamUsed = (uint16_t)(g_eventRamUsed - n->size);
    if (prev != NULL && prev->state == 0) {
        prev->size = (uint16_t)(prev->size + n->size);
        prev->next = n->next;
        if (g_taskTail == (uint8_t *)n) g_taskTail = (uint8_t *)prev;
        EvNode_Push((uint8_t *)n);
        n = prev;
        prev = prev2;
    }
    EvNode *nx = n->next;
    if (nx != NULL && nx->state == 0) {
        n->size = (uint16_t)(n->size + nx->size);
        n->next = nx->next;
        EvNode_Push((uint8_t *)nx);
    }
    if (n->next == NULL) {
        if (prev == NULL) {
            g_taskList = NULL;
            g_taskTail = NULL;
        } else {
            prev->next = NULL;
            g_taskTail = (uint8_t *)prev;
        }
        EvNode_Push((uint8_t *)n);
    }
}

/* Squeeze out every header that is neither live (low nibble 1) nor dead (state 2): copy the
 * bytes behind its block down over it (16-bit byte counts, as in the original), shift the data
 * pointers of every later header, unlink it and return it to the pool. */
void __cdecl re_EvList_Compact(void)
{
    EvNode *kept = NULL;
    EvNode *cur = TASKLIST;
    SYS_COV();
    while (cur != NULL) {
        EvNode *next = cur->next;
        if ((cur->state & 0xf) == 1 || cur->state == 2) {
            kept = cur;
        } else {
            uint32_t *dst = (uint32_t *)cur->data;
            uint32_t *src = (uint32_t *)(cur->data + cur->size);
            uint16_t move = (uint16_t)((uint16_t)(TAILNODE->size + (uint16_t)(uintptr_t)TAILNODE->data) - (uint16_t)(uintptr_t)src);
            if (move != 0) {
                for (EvNode *m = next; m != NULL; m = m->next)
                    if ((uintptr_t)m->data > (uintptr_t)cur->data) m->data -= cur->size;
                if (move & 0xfffc) {
                    uint16_t words = move >> 2;
                    do { *dst++ = *src++; words--; } while (words != 0);
                }
            }
            if (g_taskTail == (uint8_t *)cur) g_taskTail = (uint8_t *)kept;
            if (kept == NULL) g_taskList = (uint8_t *)cur->next;
            else kept->next = cur->next;
            EvNode_Push((uint8_t *)cur);
        }
        cur = next;
    }
}
