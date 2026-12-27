# Compiles SystemManagerImpl.cpp on every build: its __DATE__ and __TIME__ set a clock that runs behind.
Import("env")
env.AlwaysBuild("$BUILD_DIR/src/SystemManagerImpl.cpp.o")
