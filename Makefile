KERNELDIR ?= /lib/modules/$(shell uname -r)/build
PWD := $(shell pwd)

obj-m := panic_logger.o

all:
	$(MAKE) -C $(KERNELDIR) M=$(PWD)/src modules

clean:
	$(MAKE) -C $(KERNELDIR) M=$(PWD)/src clean
