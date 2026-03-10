/*
 * eda_defs.h
 *
 * Author: Liu Weijian
 * Date: 2026-02-07
 * Email: lweijian210@gmail.com
 *
 * Description: Core definitions and enumerations for SimpleEDA project.
 *              Defines item types, pin types, and other fundamental constants.
 *
 * Last Modified: 2026-02-07
 * Last Modified By: Liu Weijian
 *
 * Copyright (c) 2026 SimpleEDA. All rights reserved.
 */

#ifndef EDA_DEFS_H
#define EDA_DEFS_H

// --- 1. 图元类型定义 ---
// 直接使用基础枚举，默认就是 int
enum ITEM_TYPE 
{
    TYPE_NONE = 0,
    TYPE_LINE = 1,
    TYPE_ARC = 2,
    TYPE_TEXT = 3,
    TYPE_SYMBOL = 4,
    TYPE_PIN = 5,
    TYPE_WIRE = 6,
    TYPE_LABEL = 7,
    TYPE_RECTANGLE = 8,
    TYPE_POINT = 9,
    TYPE_CIRCLE
};

// --- 2. 状态标志位 ---
// 使用十六进制常量定义，方便进行按位与/或运算
const unsigned int ST_IDLE      = 0x00;
const unsigned int ST_SELECTED  = 0x01;
const unsigned int ST_HIGHLIGHT = 0x02;
const unsigned int ST_LOCKED    = 0x04;
const unsigned int ST_VISIBLE   = 0x08;


#endif