# UT-01 đầy đủ: COM đóng gói / bóc tách mọi tín hiệu của 7 khung, chạy trên PC (gcc), không cần board.
# Build 3 file chạy, mỗi file dùng bảng comgen của một ECU + vectors_<ecu>.h (gen_allmsg.py sinh).
#   make -C tests/host/com_allmsg run      -> build rồi chạy cả 3
#   make -C tests/host/com_allmsg clean
ifeq ($(origin CC),default)
CC = gcc
endif

R       := ../../..
BASE    = -std=c11 -Wall -Wextra -Werror -g -I. -I$(R)/bsw/include -I$(R)/bsw/canif -I$(R)/bsw/com -I$(R)/drivers/bxcan
COMMON  = test_com_allmsg.c $(R)/bsw/com/Com.c allmsg_types.h

.PHONY: all run clean
all: t_ecu1 t_ecu2 t_ecu3

# -I<ecu>/gen ĐỨNG TRƯỚC bsw: Com_Cfg.h của ECU đó phải được tìm trước
t_ecu1: $(COMMON) vectors_ecu1_vcu.h
	$(CC) -I$(R)/ecu1_vcu/gen $(BASE) -DVEC_HEADER='"vectors_ecu1_vcu.h"' test_com_allmsg.c $(R)/bsw/com/Com.c $(R)/ecu1_vcu/gen/Com_Cfg.c $(R)/ecu1_vcu/gen/CanIf_Cfg.c -o $@
t_ecu2: $(COMMON) vectors_ecu2_pedal.h
	$(CC) -I$(R)/ecu2_pedal/gen $(BASE) -DVEC_HEADER='"vectors_ecu2_pedal.h"' test_com_allmsg.c $(R)/bsw/com/Com.c $(R)/ecu2_pedal/gen/Com_Cfg.c $(R)/ecu2_pedal/gen/CanIf_Cfg.c -o $@
t_ecu3: $(COMMON) vectors_ecu3_body.h
	$(CC) -I$(R)/ecu3_body/gen $(BASE) -DVEC_HEADER='"vectors_ecu3_body.h"' test_com_allmsg.c $(R)/bsw/com/Com.c $(R)/ecu3_body/gen/Com_Cfg.c $(R)/ecu3_body/gen/CanIf_Cfg.c -o $@

run: all
	./t_ecu1
	./t_ecu2
	./t_ecu3

clean:
	rm -f t_ecu1 t_ecu2 t_ecu3 t_ecu1.exe t_ecu2.exe t_ecu3.exe
