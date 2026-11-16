# Unit test RTE ECU3 chạy trên PC (gcc), dùng file comgen sinh trong ecu3_body/gen, không cần board.
#   make -C tests/host/rte run      -> build rồi chạy
#   make -C tests/host/rte clean    -> xoá file chạy

# "CC ?= gcc" không đủ: make đã có sẵn CC = cc (origin "default") nên ?= không gán.
# Chỉ đổi sang gcc khi CC còn là giá trị mặc định của make; "make CC=clang" vẫn dùng được.
ifeq ($(origin CC),default)
CC = gcc
endif

# Bảng cấu hình + Rte_ECU3_Body.h lấy thẳng từ file comgen sinh
GEN     := ../../../ecu3_body/gen

CFLAGS  = -std=c11 -Wall -Wextra -Werror -g \
          -I$(GEN) -I../../../tests/host/com \
          -I../../../bsw/include -I../../../bsw/com -I../../../bsw/canif
SRCS    = test_rte_ecu3.c $(GEN)/Com_Cfg.c ../../../bsw/com/Com.c

.PHONY: all run clean

all: test_rte_ecu3

test_rte_ecu3: $(SRCS)
	$(CC) $(CFLAGS) $(SRCS) -o $@

run: test_rte_ecu3
	./test_rte_ecu3

clean:
	rm -f test_rte_ecu3 test_rte_ecu3.exe
