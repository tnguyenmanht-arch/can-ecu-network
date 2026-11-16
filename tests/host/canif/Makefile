# Unit test CanIf chạy trên PC (gcc), không cần board.
#   make -C tests/host/canif run      -> build rồi chạy
#   make -C tests/host/canif clean    -> xoá file chạy

# "CC ?= gcc" không đủ: make đã có sẵn CC = cc (origin "default") nên ?= không gán.
# Chỉ đổi sang gcc khi CC còn là giá trị mặc định của make; "make CC=clang" vẫn dùng được.
ifeq ($(origin CC),default)
CC = gcc
endif
CFLAGS  = -std=c11 -Wall -Wextra -Werror -g \
          -I../../../bsw/include -I../../../bsw/canif -I../../../bsw/com \
          -I../../../drivers/bxcan
SRCS    = test_canif.c CanIf_Cfg_test.c ../../../bsw/canif/CanIf.c

.PHONY: all run clean

all: test_canif

test_canif: $(SRCS)
	$(CC) $(CFLAGS) $(SRCS) -o $@

run: test_canif
	./test_canif

clean:
	rm -f test_canif test_canif.exe
