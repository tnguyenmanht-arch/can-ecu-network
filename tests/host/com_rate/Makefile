# UT-03: đếm số lần COM gửi mỗi PDU trong 1 s, dùng bảng comgen thật của từng ECU. Chạy trên PC (gcc).
#   make -C tests/host/com_rate run
#   make -C tests/host/com_rate clean
ifeq ($(origin CC),default)
CC = gcc
endif

R       := ../../..
BASE    = -std=c11 -Wall -Wextra -Werror -g -I$(R)/bsw/include -I$(R)/bsw/canif -I$(R)/bsw/com -I$(R)/drivers/bxcan

.PHONY: all run clean
all: r_ecu1 r_ecu2 r_ecu3

# -I<ecu>/gen ĐỨNG TRƯỚC bsw: Com_Cfg.h của ECU đó phải được tìm trước
r_ecu1: test_com_rate.c $(R)/bsw/com/Com.c
	$(CC) -I$(R)/ecu1_vcu/gen $(BASE) -DECU_1 test_com_rate.c $(R)/bsw/com/Com.c $(R)/ecu1_vcu/gen/Com_Cfg.c $(R)/ecu1_vcu/gen/CanIf_Cfg.c -o $@
r_ecu2: test_com_rate.c $(R)/bsw/com/Com.c
	$(CC) -I$(R)/ecu2_pedal/gen $(BASE) -DECU_2 test_com_rate.c $(R)/bsw/com/Com.c $(R)/ecu2_pedal/gen/Com_Cfg.c $(R)/ecu2_pedal/gen/CanIf_Cfg.c -o $@
r_ecu3: test_com_rate.c $(R)/bsw/com/Com.c
	$(CC) -I$(R)/ecu3_body/gen $(BASE) -DECU_3 test_com_rate.c $(R)/bsw/com/Com.c $(R)/ecu3_body/gen/Com_Cfg.c $(R)/ecu3_body/gen/CanIf_Cfg.c -o $@

run: all
	./r_ecu1
	./r_ecu2
	./r_ecu3

clean:
	rm -f r_ecu1 r_ecu2 r_ecu3 r_ecu1.exe r_ecu2.exe r_ecu3.exe
