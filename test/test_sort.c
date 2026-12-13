/*
 * Copyright (C) cai<sybstudy@yeah.net>. All rights reserved.
 *
 * @file    test_sort.c
 * @brief   排序测试文件
 *
 * @author  cai<sybstudy@yeah.net>
 * @date    2026-12-10
 * @version 1.0
 *
 * @note    
 *
 * @history
 *   1.0 | 2026-12-10 | cai | Initial creation.
 */

/* ========================================================================== */
/*                               Include Files                                */
/* ========================================================================== */

#include "test.h"
#include "dbuf/dbuf.h"
#include "sort/sort.h"
#define DEBUG_MOD_ID_SET    (DEBUG_MOD_TEST)
#include "plat/debug.h"

/* ========================================================================== */
/*                             Macro Definitions                              */
/* ========================================================================== */

//

/* ========================================================================== */
/*                             Type Definitions                               */
/* ========================================================================== */

/* ========================================================================== */
/*                           Function Prototypes                              */
/* ========================================================================== */

//

static int double_cmp(const void *d1, const void *d2)
{
    double *dd1 = (double*)d1;
    double *dd2 = (double*)d2;

    if(*dd1 < *dd2)
        return -1;
    else if(*dd1 > *dd2)
        return 1;
    return 0;
}

/* ========================================================================== */
/*                             Global Variables                               */
/* ========================================================================== */

double test_insert_arr[] = { 5.5, -1.2, 3.0, 8.8, 0.0, 3.0, -4.5, 7.1, 2.2, 9.9 };

double test_quick_arr[] = { 5.5, -1.2, 3.0, 8.8, 0.0, 3.0, -4.5, 7.1, 2.2, 9.9 };

/* ========================================================================== */
/*                           Function Definition                              */
/* ========================================================================== */

int test_sort()
{
    dbuf_t buf;
    dbuf_init(&buf);

    dbuf_append_snprintf(&buf, "Origin:\n");
    for(int i = 0; i < array_size(test_insert_arr); ++ i)
        dbuf_append_snprintf(&buf, "%.1f ", test_insert_arr[i]);
    dbuf_append_snprintf(&buf, "\n");

    dbuf_append_snprintf(&buf, "sort by insert:\n");
    sort_by_insert(test_insert_arr, array_size(test_insert_arr), sizeof(double), double_cmp);
    for(int i = 0; i < array_size(test_insert_arr); ++ i)
        dbuf_append_snprintf(&buf, "%.1f ", test_insert_arr[i]);
    dbuf_append_snprintf(&buf, "\n\n");

    dbuf_append_snprintf(&buf, "Origin:\n");
    for(int i = 0; i < array_size(test_quick_arr); ++ i)
        dbuf_append_snprintf(&buf, "%.1f ", test_quick_arr[i]);
    dbuf_append_snprintf(&buf, "\n");

    dbuf_append_snprintf(&buf, "sort by quick:\n");
    sort_by_quick(test_quick_arr, array_size(test_quick_arr), sizeof(double), double_cmp);
    for(int i = 0; i < array_size(test_quick_arr); ++ i)
        dbuf_append_snprintf(&buf, "%.1f ", test_quick_arr[i]);
    dbuf_append_snprintf(&buf, "\n\n");

    safe_printf("%s", dbuf_get_buffer(&buf));

    dbuf_destroy(&buf);
    return ERR_NO_ERROR;
}