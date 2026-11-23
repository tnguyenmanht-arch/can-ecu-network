# Unit test SWC Body (ECU3) chạy trên PC (gcc), không cần board.
#   make -C tests/host/swc_body run      -> build rồi chạy
#   make -C tests/host/swc_body clean    -> xoá file chạy
ifeq ($(origin CC),default)
CC = gcc
endif

SWC     := ../../../ecu3_body/swc
CFLAGS  = -std=c11 -Wall -Wextra -Werror -g -I$(SWC) -I../../../bsw/include
SRCS    = test_swc_body.c $(SWC)/SwcBody.c

.PHONY: all run clean
all: test_swc_body
test_swc_body: $(SRCS)
	$(CC) $(CFLAGS) $(SRCS) -o $@
run: test_swc_body
	./test_swc_body
clean:
	rm -f test_swc_body test_swc_body.exe
