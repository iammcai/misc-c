/*
 * Copyright (C) cai<sybstudy@yeah.net>. All rights reserved.
 *
 * @file    ssd1306.h
 * @brief   ssd1306用户态头文件
 *
 * @author  cai<sybstudy@yeah.net>
 * @date    2026-08-20
 * @version 1.0
 *
 * @note    
 *
 * @history
 *   1.0 | 2026-08-20 | cai | Initial creation.
 */

#ifndef __SSD1306_H__
#define __SSD1306_H__

/* ========================================================================== */
/*                               Include Files                                */
/* ========================================================================== */

#include "plat/compiler.h"
#include "plat/error.h"
#include "ssd1306/miscc_ssd1306.h"

/* ========================================================================== */
/*                           Function Prototypes                              */
/* ========================================================================== */

/**
 * @brief       init ssd1306 module
 */
extern void ssd1306_module_init();

/**
 * @brief       exit ssd1306 module
 */
extern void ssd1306_module_exit();

#endif