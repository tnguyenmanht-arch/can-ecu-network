/*
 * Std_Types.h — Kiểu dùng chung cho mọi module BSW (tên theo AUTOSAR).
 * C thuần, không phụ thuộc chip.
 *
 * TRÙNG TÊN VỚI TRAMPOLINE (OSEK): tpl_os.h cũng định nghĩa
 *   Std_ReturnType (typedef uint8), E_OK = 0, E_NOT_OK = 9 (tpl_os_definitions.h).
 * Cách xử lý:
 *   - E_OK, E_NOT_OK dùng chung guard E_OK_DEFINED / E_NOT_OK_DEFINED với Trampoline:
 *     file nào được include trước thì định nghĩa, file sau bỏ qua -> không cảnh báo "redefined".
 *   - Typedef Std_ReturnType trùng kiểu (unsigned char) nên C11 cho phép khai lại.
 *   - E_OK = 0 ở cả hai nơi, còn E_NOT_OK KHÁC nhau (1 ở đây, 9 ở Trampoline), và giá trị trong
 *     một file .c phụ thuộc thứ tự include.
 *   => QUY ƯỚC DỰ ÁN: chỉ so kết quả với E_OK (== E_OK / != E_OK) hoặc với mã riêng như CAN_BUSY,
 *      KHÔNG BAO GIỜ viết "== E_NOT_OK".
 */
#ifndef STD_TYPES_H
#define STD_TYPES_H

#include <stdint.h>

/* Kết quả trả về chung của các hàm API */
typedef uint8_t Std_ReturnType;

#ifndef E_OK_DEFINED
#define E_OK_DEFINED
#define E_OK      0       /* thành công (giống Trampoline) */
#endif

#ifndef E_NOT_OK_DEFINED
#define E_NOT_OK_DEFINED
#define E_NOT_OK  1       /* thất bại (Trampoline dùng 9: xem quy ước ở đầu file) */
#endif

#endif /* STD_TYPES_H */
