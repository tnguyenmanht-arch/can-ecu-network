# Test loopback chuỗi Com → CanIf → Can trên STM32F103 (cấu hình ECU2). CHỈ BUILD, không nạp.
#   scripts/f103_build.sh tests/target/ecu2_com_loopback          -> build
#   scripts/f103_build.sh tests/target/ecu2_com_loopback clean    -> xoá build/

REPO_ROOT := ../../..
TARGET    := ecu2_com_loopback

SRCS := main.c cfg/Com_Cfg.c cfg/CanIf_Cfg.c \
        $(REPO_ROOT)/bsw/com/Com.c $(REPO_ROOT)/bsw/canif/CanIf.c \
        $(REPO_ROOT)/drivers/bxcan/Can.c \
        $(REPO_ROOT)/drivers/mcu/stm32f103/can_port_f103.c \
        $(REPO_ROOT)/drivers/mcu/stm32f103/schm_com_f103.c

INCS := -Icfg -I$(REPO_ROOT)/bsw/include -I$(REPO_ROOT)/bsw/com \
        -I$(REPO_ROOT)/bsw/canif -I$(REPO_ROOT)/drivers/bxcan

include $(REPO_ROOT)/drivers/mcu/stm32f103/stm32f103.mk
