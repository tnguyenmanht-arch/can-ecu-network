# Unit test SWC Pedal (ECU2) chạy trên PC (gcc), không cần board.
#   make -C tests/host/swc_pedal run      -> build rồi chạy
ifeq ($(origin CC),default)
CC = gcc
endif

SWC     := ../../../ecu2_pedal/swc
CFLAGS  = -std=c11 -Wall -Wextra -Werror -g -I$(SWC)
SRCS    = test_swc_pedal.c $(SWC)/SwcPedal.c

.PHONY: all run clean
all: test_swc_pedal
test_swc_pedal: $(SRCS)
	$(CC) $(CFLAGS) $(SRCS) -o $@
run: test_swc_pedal
	./test_swc_pedal
clean:
	rm -f test_swc_pedal test_swc_pedal.exe
