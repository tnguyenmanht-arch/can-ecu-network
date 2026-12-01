# Firmware ECU2 Pedal (STM32F103, không OS). CHỈ BUILD, không nạp.
#   scripts/f103_build.sh ecu2_pedal          -> build
#   scripts/f103_build.sh ecu2_pedal clean    -> xoá build/
# Bảng COM/CanIf + RTE lấy từ gen/ (comgen sinh). cfg/ là bản viết tay cũ, KHÔNG dùng.

REPO_ROOT := ..
TARGET    := ecu2_pedal

SRCS := main.c swc/SwcPedal.c gen/Com_Cfg.c gen/CanIf_Cfg.c \
        $(REPO_ROOT)/bsw/com/Com.c $(REPO_ROOT)/bsw/canif/CanIf.c \
        $(REPO_ROOT)/drivers/bxcan/Can.c \
        $(REPO_ROOT)/drivers/mcu/stm32f103/can_port_f103.c \
        $(REPO_ROOT)/drivers/mcu/stm32f103/schm_com_f103.c \
        $(REPO_ROOT)/drivers/mcu/stm32f103/adc_f103.c

INCS := -Igen -Iswc -I$(REPO_ROOT)/bsw/include -I$(REPO_ROOT)/bsw/com \
        -I$(REPO_ROOT)/bsw/canif -I$(REPO_ROOT)/drivers/bxcan

include $(REPO_ROOT)/drivers/mcu/stm32f103/stm32f103.mk
