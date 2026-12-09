# Unit test module đo thời gian AppMeas (ECU1, test E6 / E8) chạy trên PC (gcc), không cần board.
#   make -C tests/host/app_meas run      -> build rồi chạy
#   make -C tests/host/app_meas clean    -> xoá file chạy
ifeq ($(origin CC),default)
CC = gcc
endif

MEAS    := ../../../ecu1_vcu/meas
CFLAGS  = -std=c11 -Wall -Wextra -Werror -Wconversion -g -I$(MEAS)
SRCS    = test_app_meas.c $(MEAS)/AppMeas.c
HDRS    = $(MEAS)/AppMeas.h

.PHONY: all run clean
all: test_app_meas
test_app_meas: $(SRCS) $(HDRS)
	$(CC) $(CFLAGS) $(SRCS) -o $@
run: test_app_meas
	./test_app_meas

clean:
	rm -f test_app_meas test_app_meas.exe
