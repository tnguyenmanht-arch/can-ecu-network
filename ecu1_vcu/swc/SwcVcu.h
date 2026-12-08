/*
 * SwcVcu.h — SWC của ECU1 VCU: khoá điện, READY, cài số, mô hình xe + pin, cảnh báo cửa.
 * C thuần: KHÔNG chạm thanh ghi, KHÔNG gọi COM/OS -> unit test trên PC (tests/host/swc_vcu).
 * Đặc tả: docs/ecu1-vcu-spec.md (mã V-01…V-12, Bảng A, mục 5–6).
 *
 * Luồng ở ECU1 (Task_10ms, Trampoline, USEFLOAT = TRUE):
 *   ① main/task đọc PD3, PE1 (thô)  ② Com_MainFunctionRx -> Rte_Read_* (kèm mã trả về)
 *   -> SwcVcu_Step (③ khoá điện/READY, ④ số -> tốc độ -> vòng quay -> pin, ⑤ cảnh báo cửa)
 *   -> task ghi buzzer PA8, LED PE2   ⑥ Rte_Write_* (giá trị THÔ trong SwcVcu_OutType)
 *   ⑦ Com_MainFunctionTx
 *
 * Hàm dùng float (FPU của F407). Chỉ gọi từ task có USEFLOAT = TRUE, KHÔNG gọi từ ISR.
 */
#ifndef SWC_VCU_H
#define SWC_VCU_H

#include <stdint.h>
#include "Rte_Types.h"

#define SWC_VCU_PERIOD_MS     10U      /* SwcVcu_Step phải được gọi đúng mỗi 10 ms */

/* Bit của pinsLow: 1 = chân đang ở mức THẤP (đọc thô, SWC tự chống dội 50 ms) */
#define VCU_IN_IGN      (1U << 0)   /* PD3 thấp = khoá điện ON (công tắc số 1 gạt về phía USB-C) */
#define VCU_IN_K1       (1U << 1)   /* PE1 thấp = đang nhấn K1 */

/* Bit của doors (BodyStatus): 1 = cửa mở */
#define VCU_DOOR_FL     (1U << 0)
#define VCU_DOOR_FR     (1U << 1)
#define VCU_DOOR_RL     (1U << 2)
#define VCU_DOOR_RR     (1U << 3)

/* Mã số theo DBC 1.0 (Gear, GearActual) */
#define VCU_GEAR_P      0U
#define VCU_GEAR_R      1U
#define VCU_GEAR_N      2U
#define VCU_GEAR_D      3U

/* DoorWarnLevel theo DBC 1.0 (VCU không bao giờ gửi 7 = SNA) */
#define VCU_DWL_OFF       0U
#define VCU_DWL_REMINDER  1U
#define VCU_DWL_WARNING   2U
#define VCU_DWL_UNKNOWN   3U

/* Mỗi tín hiệu nhận kèm mã trả về của Rte_Read_* (RTE_E_OK / RTE_E_INVALID / RTE_E_MAX_AGE_EXCEEDED).
 * Giá trị là giá trị THÔ trên dây, như Rte_Read_* trả ra. */
typedef struct
{
    uint8_t        pinsLow;                      /* VCU_IN_* */
    Std_ReturnType accelSt;  int32_t accel;      /* Pedal.AccelPedal_pct: thô × 0,5 %, 255 = SNA */
    Std_ReturnType brakeSt;  int32_t brake;      /* Pedal.Brake: 0/1, không có SNA */
    Std_ReturnType gearSt;   int32_t gear;       /* Pedal.Gear: 0 P, 1 R, 2 N, 3 D, 7 SNA */
    Std_ReturnType bodySt;   uint8_t doors;      /* BodyStatus.DoorFL..RR gom thành VCU_DOOR_* (cùng 1 PDU) */
} SwcVcu_InType;

typedef struct
{
    /* VehSpeed 0x100 (thô) */
    int32_t vehicleSpeed;   /* × 0,01 km/h, 0..15000 */
    int32_t motorRpm;       /* rpm, có dấu: âm khi xe đang lùi */
    int32_t gearActual;     /* VCU_GEAR_* */
    /* VcuStatus 0x110 */
    uint8_t ignitionOn;
    uint8_t readyState;
    uint8_t pedalLost;      /* 1 = mất khung Pedal quá 100 ms (KHÔNG gồm ga SNA) */
    uint8_t bodyLost;       /* 1 = mất khung BodyStatus quá 500 ms */
    uint8_t doorWarnLevel;  /* VCU_DWL_* */
    /* Battery 0x400 (thô) */
    int32_t soc;            /* × 0,5 % */
    int32_t battVoltage;    /* × 0,1 V */
    uint8_t lowBattWarn;
    /* Đầu ra phần cứng, task ghi ra chân */
    uint8_t buzzer;         /* 1 = PA8 kêu */
    uint8_t ledWarn;        /* 1 = LED PE2 sáng */
    /* Giá trị vật lý, để debug / unit test (không gửi lên bus) */
    float   speedKmh;
    float   socPct;
} SwcVcu_OutType;

/* Đặt lại mọi trạng thái như lúc bật nguồn: khoá điện OFF, chưa READY, số P, chiều tiến, đứng yên,
 * SOC 80 %, ga chưa được phép (phải về 0 một lần), mức cảnh báo Off.
 * Ai gọi: main lúc khởi động (và unit test). */
void SwcVcu_Init(void);

/* Một lượt 10 ms. Không chờ, không chạm phần cứng.
 * Ai gọi: Task_10ms (và unit test). */
void SwcVcu_Step(const SwcVcu_InType *in, SwcVcu_OutType *out);

/* CHỈ DÙNG CHO UNIT TEST: đặt SOC (%) để kiểm ngưỡng 20/22 % mà không phải chạy hàng chục phút.
 * Firmware không gọi hàm này. */
void SwcVcu_TestSetSoc(float socPct);

#endif /* SWC_VCU_H */
