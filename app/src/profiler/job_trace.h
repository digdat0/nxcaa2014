#pragma once
// Diagnostic only. Included by tools/job_trace.py after guest code generation.
#if defined(__SWITCH__)
extern "C" void NcaaJobEvent(unsigned, unsigned, unsigned, unsigned, unsigned, unsigned);
#define NCAA_JOB(k,a,b,c,d) NcaaJobEvent(k, ctx.r13.u32, a, b, c, d)
#define NCAA_POP_START() unsigned ncaaStart
#define NCAA_POP_TICK() asm volatile("mrs %x0, cntpct_el0" : "=r"(ncaaStart) :: "memory")
#else
#define NCAA_JOB(...) ((void)0)
#define NCAA_POP_START()
#define NCAA_POP_TICK() ((void)0)
#endif
