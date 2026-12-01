all:
	$(MAKE) -C src KERNELDIR=$(KERNELDIR)

clean:
	$(MAKE) -C src clean
