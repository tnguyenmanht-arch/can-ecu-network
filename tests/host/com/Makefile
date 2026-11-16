# Unit test COM chạy trên PC (gcc), không cần board.
#   make -C tests/host/com run      -> build rồi chạy
#   make -C tests/host/com clean    -> xoá file chạy

# "CC ?= gcc" không đủ: make đã có sẵn CC = cc (origin "default") nên ?= không gán.
# Chỉ đổi sang gcc khi CC còn là giá trị mặc định của make; "make CC=clang" vẫn dùng được.
ifeq ($(origin CC),default)
CC = gcc
endif

# -I. ĐỨNG ĐẦU: Com_Cfg.h của test (thư mục này) phải được tìm trước mọi Com_Cfg.h khác
CFLAGS  = -std=c11 -Wall -Wextra -Werror -g \
          -I. \
          -I../../../bsw/include -I../../../bsw/canif -I../../../bsw/com \
          -I../../../drivers/bxcan
SRCS    = test_com.c Com_Cfg_test.c ../../../bsw/com/Com.c

.PHONY: all run clean

all: test_com

test_com: $(SRCS) Com_Cfg.h golden_vectors.h
	$(CC) $(CFLAGS) $(SRCS) -o $@

run: test_com
	./test_com

clean:
	rm -f test_com test_com.exe
