// SPDX-License-Identifier: GPL-2.0-only
/*
 * panic_logger.ko - detailed kernel panic / OOM / die logger
 *
 * Hooks panic / die / oom_kill_process with kprobes and dumps CPU, process,
 * and stack to dmesg/pstore before the kernel dies.
 */

#include <linux/delay.h>
#include <linux/fs.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/kprobes.h>
#include <linux/module.h>
#include <linux/moduleparam.h>
#include <linux/proc_fs.h>
#include <linux/ptrace.h>
#include <linux/sched.h>
#include <linux/sched/loadavg.h>
#include <linux/seq_file.h>
#include <linux/smp.h>
#include <linux/string.h>
#include <linux/uaccess.h>
#include <linux/version.h>
#include <linux/workqueue.h>
#include <linux/mm.h>
#include <asm/ptrace.h>

MODULE_LICENSE("GPL");
MODULE_AUTHOR("droidspaces-panic-logger");
MODULE_DESCRIPTION("Detailed kernel panic / OOM / die logger via kprobes");

static int period_sec = 30;
module_param(period_sec, int, 0644);
MODULE_PARM_DESC(period_sec, "periodic status dump interval in seconds (0=disable)");

static unsigned long hit_count;
static struct delayed_work periodic_work;

static void dump_context(const char *tag, struct pt_regs *regs)
{
    pr_emerg("panic_logger[%s]: cpu=%d pid=%d comm=%s\n",
             tag, smp_processor_id(), current->pid, current->comm);
    dump_stack();
    pr_emerg("panic_logger[%s]: mem: totalram=%lu freelow=%ld\n",
             tag,
             (unsigned long)totalram_pages(),
             (long)si_mem_available());
}

static int __nocfi panic_pre(struct kprobe *p, struct pt_regs *regs)
{
    pr_emerg("panic_logger: *** panic() entered ***\n");
    dump_context("panic", regs);
    hit_count++;
    return 0;
}

static int __nocfi die_pre(struct kprobe *p, struct pt_regs *regs)
{
    pr_emerg("panic_logger: *** die()/oops entered ***\n");
    dump_context("die", regs);
    hit_count++;
    return 0;
}

static int __nocfi oom_pre(struct kprobe *p, struct pt_regs *regs)
{
    pr_warn("panic_logger: *** oom_kill_process entered ***\n");
    dump_context("oom", regs);
    hit_count++;
    return 0;
}

static struct kprobe kp_panic = {
    .symbol_name = "panic",
    .pre_handler = panic_pre,
};
static struct kprobe kp_die = {
    .symbol_name = "die",
    .pre_handler = die_pre,
};
static struct kprobe kp_oom = {
    .symbol_name = "oom_kill_process",
    .pre_handler = oom_pre,
};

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

static int panic_logger_show(struct seq_file *m, void *v)
{
    seq_printf(m, "panic_logger hits: %lu\n", hit_count);
    seq_printf(m, "period_sec: %d\n", period_sec);
    seq_printf(m, "enable_regs: %d\n", enable_regs);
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

    ret = register_kprobe(&kp_panic);
    if (ret < 0)
        pr_warn("panic_logger: kprobe panic failed (%d)\n", ret);
    else
        pr_info("panic_logger: hooked panic\n");

    ret = register_kprobe(&kp_die);
    if (ret < 0)
        pr_warn("panic_logger: kprobe die failed (%d)\n", ret);
    else
        pr_info("panic_logger: hooked die\n");

    ret = register_kprobe(&kp_oom);
    if (ret < 0)
        pr_warn("panic_logger: kprobe oom failed (%d)\n", ret);
    else
        pr_info("panic_logger: hooked oom_kill_process\n");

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
    unregister_kprobe(&kp_panic);
    unregister_kprobe(&kp_die);
    unregister_kprobe(&kp_oom);
    if (proc_entry)
        remove_proc_entry("panic_logger", NULL);
    pr_info("panic_logger: unloaded (hits=%lu)\n", hit_count);
}

module_init(panic_logger_init);
module_exit(panic_logger_exit);
