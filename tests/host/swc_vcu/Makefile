# Unit test SWC VCU (ECU1) chạy trên PC (gcc), không cần board.
#   make -C tests/host/swc_vcu run      -> build rồi chạy
#   make -C tests/host/swc_vcu clean    -> xoá file chạy
ifeq ($(origin CC),default)
CC = gcc
endif

SWC     := ../../../ecu1_vcu/swc
CFLAGS  = -std=c11 -Wall -Wextra -Werror -Wdouble-promotion -g -I$(SWC) -I../../../bsw/include
SRCS    = test_swc_vcu.c $(SWC)/SwcVcu.c
HDRS    = $(SWC)/SwcVcu.h

.PHONY: all run clean
all: test_swc_vcu
test_swc_vcu: $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) $(SRCS) -o $@
run: test_swc_vcu
	./test_swc_vcu

clean:
	rm -f test_swc_vcu test_swc_vcu.exe
