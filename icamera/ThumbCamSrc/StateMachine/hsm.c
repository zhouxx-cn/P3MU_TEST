/**
 * @file    hsm.c
 * @brief   Hierarchical state machines for designing event-driven systems.
 * @copyright  (c) 2024, yezenghui, <y956370541@163.com>
 * @license MIT
 * @note    基于开源 HSM 框架（MIT，https://github.com/Ye-Zenghui/hsm）拷贝，
 *          引擎逻辑与原版保持一致。
 *          仅允许 HFSM 单线程（见 thumcam_hsm.c 派发线程）调用 hsm_dispatch，
 *          多线程并发派发会破坏 current/last 一致性。
 *
 *          适配改动（相对原版）：
 *          1. ENTRY/EXIT 回调内禁止发起状态跳转（否则破坏 current/last 一致性）；
 *          2. target 是当前激活祖先时不重 ENTRY（"停组待机"语义，见 doc 例 8）；
 *          3. current/last 空指针防护（未初始化派发/非法跳转目标不致崩溃）。
 */

#include "hsm.h"

static HSM_RET_T top_state_func(hsm_obj_t *me, hsm_event_t *e)
{
    (void)me;
    (void)e;
    /* 根状态兜底：吞掉一切未处理事件，防止指针越界到 NULL 父状态 */
    return HSM_RET_HANDLED;
}

const hsm_t top_state = {.name = "top_state", .parent = NULL, .state_func = top_state_func};

/*求 source 与 target 的最近公共祖先（source 的某个祖先，同时也是 target 的祖先）*/
static const hsm_t *hsm_lca(const hsm_t *source, const hsm_t *target)
{
    const hsm_t *p = source;

    if (source == target)
    {
        /*同一个状态：公共祖先就是它自己（hsm_is_child 不把自身视为自己的祖先）*/
        return source;
    }

    while (p != NULL && p != &top_state && !hsm_is_child(p, target))
    {
        p = p->parent;
    }

    return p;
}

/*发送 ENTRY/EXIT 事件，并防止回调内非法发起状态跳转*/
static void hsm_call_state(hsm_obj_t *me, const hsm_t *s, HSM_SIG_T sig)
{
    hsm_t *cur_guard = me->current;
    hsm_t *last_guard = me->last;

    s->state_func(me, hsm_event_make(sig, NULL));

    if (me->current != cur_guard)
    {
        /* ENTRY/EXIT 回调内禁止 HSM_TRAN，否则会破坏当前转换的 current/last 一致性；
         * 回滚到回调前值（last 也要还原，只还原 current 会污染 last） */
        HSM_ASSERT(0);
        me->current = cur_guard;
        me->last = last_guard;
    }
}

static void hsm_tran_ex(hsm_obj_t *me)
{
    int idx = 0;
    const hsm_t *chain[HSM_MAX_LEVEL] = {NULL};
    hsm_t *source = me->last;
    hsm_t *target = me->current;
    const hsm_t *lca_in; /*进入链的公共祖先*/
    const hsm_t *p;

    if (source == NULL || target == NULL)
    {
        return; /* 空指针防护：状态机未初始化或 HSM_TRAN 目标非法时不执行转换 */
    }

    if (source == target)
    {
        /*自跳转：不退出也不进入*/
        return;
    }

    lca_in = hsm_lca(source, target);

    /*目标已是激活链的祖先（如子状态切回父组）：祖先保持激活不重 ENTRY，
     *只退 source 链到该祖先之下（UML：already active 的状态不重进入），
     *进入链为空时 chain[0]==NULL，INIT 也不发，current 停在该祖先*/
    if (hsm_is_child(target, source))
    {
        lca_in = target;
    }

    /* 1. 退出链：source 链中不属于目标链（target 本身或其祖先）的状态，
     *    自底向上逐个发 HSM_EXIT_SIG（先子后父，父状态最后退出） */
    for (p = source; p != NULL; p = p->parent)
    {
        if (p != target && !hsm_is_child(p, target))
        {
            hsm_call_state(me, p, HSM_EXIT_SIG);
        }
    }

    /* 2. 收集 target 侧需要进入的状态链（自顶向下入栈） */
    p = target;
    while (p != NULL && p != lca_in)
    {
        HSM_ASSERT(idx < HSM_MAX_LEVEL);

        chain[idx++] = p;

        p = p->parent;
    }

    /* 3. 自顶向下依次进入（先父后子） */
    while (idx > 0)
    {
        hsm_call_state(me, chain[--idx], HSM_ENTRY_SIG);
    }

    /* 4. 最内层状态若返回 TRAN，则继续下钻到其默认子状态 */
    if (chain[0])
    {
        if (HSM_RET_TRAN == chain[0]->state_func(me, hsm_event_make(HSM_INIT_SIG, NULL)))
        {
            hsm_tran_ex(me);
        }
    }
}

void hsm_init(hsm_obj_t *me, hsm_t *init_state)
{
    const hsm_t *chain[HSM_MAX_LEVEL] = {NULL};
    const hsm_t *h = init_state;
    int idx = 0;

    me->current = init_state;
    me->last = init_state;

    /* 自底向上收集初始状态链，再自顶向下进入 */
    for (; h != NULL; h = h->parent)
    {
        HSM_ASSERT(idx < HSM_MAX_LEVEL);
        chain[idx++] = h;
    }

    while (idx > 0)
    {
        hsm_call_state(me, chain[--idx], HSM_ENTRY_SIG);
    }

    if (HSM_RET_TRAN == me->current->state_func(me, hsm_event_make(HSM_INIT_SIG, NULL)))
    {
        hsm_tran_ex(me);
    }
}

bool hsm_is_child(const hsm_t *parent, const hsm_t *child)
{
    const hsm_t *h = child->parent;
    for (; h != NULL; h = h->parent)
    {
        if (h == parent)
        {
            return true;
        }
    }

    return false;
}

void hsm_dispatch(hsm_obj_t *me, hsm_event_t *e)
{
    HSM_RET_T ret = HSM_RET_HANDLED;
    const hsm_t *h = me->current;

    if (!e || me->current == NULL)
    {
        return; /* 空指针防护：事件为空或状态机尚未初始化 */
    }

    /* 事件上浮：当前状态返回 UNHANDLED 则交给父状态，直到根状态 */
    for (;;)
    {
        ret = h->state_func(me, e);
        if (ret != HSM_RET_UNHANDLED)
        {
            break;
        }

        h = h->parent;
        if (h == NULL)
        {
            break;
        }
    }

    if (ret == HSM_RET_TRAN)
    {
        hsm_tran_ex(me);
    }
}
