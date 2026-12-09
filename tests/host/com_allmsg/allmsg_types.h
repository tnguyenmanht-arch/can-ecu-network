/*
 * allmsg_types.h — Kiểu dữ liệu của một ca test UT-01 đầy đủ (vectors_<ecu>.h do gen_allmsg.py sinh).
 */
#ifndef ALLMSG_TYPES_H
#define ALLMSG_TYPES_H

#include <stdint.h>

#define ALLMSG_MAX_SIG 8u          /* message nhiều tín hiệu nhất trong DBC 1.0: BodyStatus 7 */

typedef struct
{
    uint8_t sig;                   /* COM_SIG_<tên> trong bảng comgen của ECU */
    int32_t raw;                   /* giá trị thô cantools */
} AllMsgSig;

typedef struct
{
    uint16_t   canId;
    const char *name;              /* "Message/bộ giá trị", để in khi sai */
    uint8_t    data[8];            /* 8 byte cantools.encode */
    uint8_t    nSig;
    AllMsgSig  sigs[ALLMSG_MAX_SIG];
} AllMsgCase;

#endif /* ALLMSG_TYPES_H */
