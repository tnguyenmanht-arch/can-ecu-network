# Unit test SWC Body (ECU3) chạy trên PC (gcc), không cần board.
#   make -C tests/host/swc_body run        -> build rồi chạy (cờ SWC_BODY_TURN_SWAP theo SwcBody.h)
#   make -C tests/host/swc_body run-swap   -> build và chạy với cả SWC_BODY_TURN_SWAP = 0 và = 1
#   make -C tests/host/swc_body clean      -> xoá file chạy
ifeq ($(origin CC),default)
CC = gcc
endif

SWC     := ../../../ecu3_body/swc
CFLAGS  = -std=c11 -Wall -Wextra -Werror -g -I$(SWC) -I../../../bsw/include
SRCS    = test_swc_body.c $(SWC)/SwcBody.c
HDRS    = $(SWC)/SwcBody.h

.PHONY: all run run-swap clean
all: test_swc_body
test_swc_body: $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) $(SRCS) -o $@
run: test_swc_body
	./test_swc_body

# Cùng mã nguồn, build 2 lần với giá trị cờ khác nhau (SwcBody.h bọc #ifndef nên -D thắng)
test_swc_body_swap0 test_swc_body_swap1: test_swc_body_swap%: $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) -DSWC_BODY_TURN_SWAP=$*U $(SRCS) -o $@
run-swap: test_swc_body_swap0 test_swc_body_swap1
	./test_swc_body_swap0
	./test_swc_body_swap1

clean:
	rm -f test_swc_body test_swc_body.exe test_swc_body_swap0 test_swc_body_swap0.exe test_swc_body_swap1 test_swc_body_swap1.exe
