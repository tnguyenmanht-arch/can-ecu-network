# Test loopback cho module Can (MCAL) trên STM32F103 (GĐ 5). CHỈ BUILD, không nạp.
#   scripts/f103_build.sh tests/target/can_mcal_loopback          -> build
#   scripts/f103_build.sh tests/target/can_mcal_loopback clean    -> xoá build/

REPO_ROOT := ../../..
TARGET    := can_mcal_loopback

# Driver CAN: module Can (Can.c, MCAL). bxcan.c (GĐ 4) đã xoá, code cũ ở tag gd4-bxcan
SRCS := main.c \
        $(REPO_ROOT)/drivers/bxcan/Can.c \
        $(REPO_ROOT)/drivers/mcu/stm32f103/can_port_f103.c

INCS := -I$(REPO_ROOT)/drivers/bxcan \
        -I$(REPO_ROOT)/bsw/include \
        -I$(REPO_ROOT)/bsw/canif

include $(REPO_ROOT)/drivers/mcu/stm32f103/stm32f103.mk
