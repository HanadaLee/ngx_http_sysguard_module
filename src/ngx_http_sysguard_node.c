/*
 * Copyright (C) 2010-2015 Alibaba Group Holding Limited
 * Copyright (C) YoungJoo Kim (vozlt)
 * Copyright (C) Hanada
 */


#include "ngx_http_sysguard_module.h"


#define NGX_HTTP_SYSGUARD_EXACT_LIMIT  9007199254740992.0  /* 2^53 */


static void
ngx_http_sysguard_rt_remove(ngx_http_sysguard_rt_t *rt)
{
    /* Removing the oldest sample lowers every remaining weight by one. */
    if (rt->weighted >= NGX_HTTP_SYSGUARD_EXACT_LIMIT) {
        rt->recalculate = 1;
    }

    rt->weighted -= rt->total;
    rt->total -= rt->samples[rt->first].elapsed;
    rt->first = (rt->first + 1) % rt->capacity;
    rt->count--;

    if (rt->count == 0) {
        rt->total = 0;
        rt->weighted = 0;
        rt->recalculate = 0;
    }
}


void
ngx_http_sysguard_rt_add(ngx_http_sysguard_rt_t *rt, ngx_msec_t elapsed)
{
    ngx_uint_t  i;

    if (rt->count == rt->capacity) {
        ngx_http_sysguard_rt_remove(rt);
    }

    i = (rt->first + rt->count) % rt->capacity;
    rt->samples[i].time = ngx_current_msec;
    rt->samples[i].elapsed = elapsed;

    rt->count++;
    rt->total += elapsed;
    rt->weighted += (double) elapsed * rt->count;
}


ngx_msec_t
ngx_http_sysguard_rt_average(ngx_http_sysguard_rt_t *rt, ngx_msec_t period,
    ngx_uint_t method)
{
    double          weights;
    ngx_uint_t      i, n;
    ngx_msec_int_t  age;

    while (rt->count) {
        age = (ngx_msec_int_t) (ngx_current_msec
                               - rt->samples[rt->first].time);

        if (age >= 0 && (ngx_msec_t) age < period) {
            break;
        }

        ngx_http_sysguard_rt_remove(rt);
    }

    if (rt->count == 0) {
        return 0;
    }

    /* Restore the sums if a removal exceeded double's integer precision. */
    if (rt->recalculate) {
        rt->total = 0;
        rt->weighted = 0;

        for (n = 0; n < rt->count; n++) {
            i = (rt->first + n) % rt->capacity;
            rt->total += rt->samples[i].elapsed;
            rt->weighted += (double) rt->samples[i].elapsed * (n + 1);
        }

        rt->recalculate = 0;
    }

    if (method == NGX_HTTP_SYSGUARD_AVERAGE_WMA) {
        weights = (double) rt->count * (rt->count + 1) / 2;
        return (ngx_msec_t) (rt->weighted / weights);
    }

    return (ngx_msec_t) (rt->total / rt->count);
}
