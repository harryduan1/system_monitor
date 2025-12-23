all: ENV_VARS
	rm -rf build
	mkdir build
	cd build && cmake .. -DCMAKE_TOOLCHAIN_FILE=${PROJECT_ROOT}/cmake/aarch64.cmake && make -j8

x86:
	rm -rf build-x86
	mkdir build-x86
	cd build-x86 && cmake .. && make -j8

.PHONY: ENV_VARS
ENV_VARS:
	@if [ -z "${PROJECT_ROOT}" ] ; then \
	  (echo "Environment is not ready, please source ./set_env.sh first") && false; \
	fi