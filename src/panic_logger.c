// SPDX-License-Identifier: GPL-2.0-only
/*
 * panic_logger.ko - detailed kernel panic / OOM / die logger
 *
 * Uses the kernel's official notifier chains (panic / die / oom) instead of
 * kprobes: far more portable across KMI versions and avoids the risk of a
 * probe on a hot path making things worse.
 */

#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/atomic.h>
#include <linux/moduleparam.h>
#include <linux/notifier.h>
#include <linux/oom.h>
/* panic_notifier_list is declared in kernel/panic.c; declare it ourselves */
extern struct atomic_notifier_head panic_notifier_list;
#include <linux/proc_fs.h>
#include <linux/ptrace.h>
#include <linux/sched.h>
#include <linux/sched/loadavg.h>
#include <linux/seq_file.h>
#include <linux/smp.h>
#include <linux/kdebug.h>
#include <linux/mm.h>
#include <linux/workqueue.h>

MODULE_LICENSE("GPL");
MODULE_AUTHOR("droidspaces-panic-logger");
MODULE_DESCRIPTION("Detailed kernel panic / OOM / die logger via notifier chains");

static int period_sec = 30;
module_param(period_sec, int, 0644);
MODULE_PARM_DESC(period_sec, "periodic status dump interval in seconds (0=disable)");

static unsigned long hit_count;
static atomic_t logging_guard = ATOMIC_INIT(0);
static struct delayed_work periodic_work;

static void dump_context(const char *tag, struct pt_regs *regs)
{
    pr_emerg("panic_logger[%s]: cpu=%d pid=%d comm=%s\n",
             tag, smp_processor_id(), current ? current->pid : -1,
             current ? current->comm : "?");
    dump_stack();
    pr_emerg("panic_logger[%s]: mem: totalram=%lu freelow=%ld\n",
             tag,
             (unsigned long)totalram_pages(),
             (long)si_mem_available());
}

/* ---------- panic notifier ---------- */
static int panic_cb(struct notifier_block *nb, unsigned long code, void *data)
{
    if (atomic_cmpxchg(&logging_guard, 0, 1) != 0)
        return NOTIFY_DONE;
    pr_emerg("panic_logger: *** panic() notified ***\n");
    dump_context("panic", NULL);
    hit_count++;
    atomic_set(&logging_guard, 0);
    return NOTIFY_DONE;
}

static struct notifier_block panic_nb = {
    .notifier_call = panic_cb,
};

/* ---------- die / oops notifier ---------- */
static int die_cb(struct notifier_block *nb, unsigned long val, void *data)
{
    struct die_args *args = data;
    if (atomic_cmpxchg(&logging_guard, 0, 1) != 0)
        return NOTIFY_DONE;
    pr_emerg("panic_logger: *** die()/oops notified (val=%lu) ***\n", val);
    dump_context("die", args ? args->regs : NULL);
    hit_count++;
    atomic_set(&logging_guard, 0);
    return NOTIFY_DONE;
}

static struct notifier_block die_nb = {
    .notifier_call = die_cb,
};

/* ---------- oom notifier ---------- */
static int oom_cb(struct notifier_block *nb, unsigned long val, void *data)
{
    if (atomic_cmpxchg(&logging_guard, 0, 1) != 0)
        return NOTIFY_DONE;
    pr_warn("panic_logger: *** oom notified ***\n");
    dump_context("oom", NULL);
    hit_count++;
    atomic_set(&logging_guard, 0);
    return NOTIFY_DONE;
}

static struct notifier_block oom_nb = {
    .notifier_call = oom_cb,
};

/* ---------- periodic status dump ---------- */
static void periodic_fn(struct work_struct *w)
{
    if (period_sec > 0) {
        pr_info("panic_logger: periodic cpu=%d loadavg=%lu.%02lu cpus=%d hits=%lu\n",
                smp_processor_id(),
                (unsigned long)(avenrun[0] >> 11),
                (unsigned long)(((avenrun[0] & 0x7ff) * 100) >> 11),
                num_online_cpus(),
                hit_count);
        schedule_delayed_work(&periodic_work, msecs_to_jiffies(period_sec * 1000));
    }
}

/* ---------- /proc interface ---------- */
static int panic_logger_show(struct seq_file *m, void *v)
{
    seq_printf(m, "panic_logger hits: %lu\n", hit_count);
    seq_printf(m, "period_sec: %d\n", period_sec);
    seq_printf(m, "cpus: %d\n", num_online_cpus());
    return 0;
}

static int panic_logger_open(struct inode *inode, struct file *file)
{
    return single_open(file, panic_logger_show, NULL);
}

static const struct proc_ops panic_logger_proc_ops = {
    .proc_open = panic_logger_open,
    .proc_read = seq_read,
    .proc_lseek = seq_lseek,
    .proc_release = single_release,
};

static struct proc_dir_entry *proc_entry;

static int __init panic_logger_init(void)
{
    int ret;

    ret = atomic_notifier_chain_register(&panic_notifier_list, &panic_nb);
    if (ret < 0)
        pr_warn("panic_logger: panic notifier register failed (%d)\n", ret);
    else
        pr_info("panic_logger: hooked panic notifier\n");

    ret = register_die_notifier(&die_nb);
    if (ret < 0)
        pr_warn("panic_logger: die notifier register failed (%d)\n", ret);
    else
        pr_info("panic_logger: hooked die notifier\n");

    ret = register_oom_notifier(&oom_nb);
    if (ret < 0)
        pr_warn("panic_logger: oom notifier register failed (%d)\n", ret);
    else
        pr_info("panic_logger: hooked oom notifier\n");

    proc_entry = proc_create("panic_logger", 0444, NULL, &panic_logger_proc_ops);
    if (!proc_entry)
        pr_warn("panic_logger: proc_create failed\n");

    if (period_sec > 0) {
        INIT_DELAYED_WORK(&periodic_work, periodic_fn);
        schedule_delayed_work(&periodic_work, msecs_to_jiffies(period_sec * 1000));
    }

    pr_info("panic_logger: loaded (period=%ds)\n", period_sec);
    return 0;
}

static void __exit panic_logger_exit(void)
{
    cancel_delayed_work_sync(&periodic_work);
    atomic_notifier_chain_unregister(&panic_notifier_list, &panic_nb);
    unregister_die_notifier(&die_nb);
    unregister_oom_notifier(&oom_nb);
    if (proc_entry)
        remove_proc_entry("panic_logger", NULL);
    pr_info("panic_logger: unloaded (hits=%lu)\n", hit_count);
}

module_init(panic_logger_init);
module_exit(panic_logger_exit);
