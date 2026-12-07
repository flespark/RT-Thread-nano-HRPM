import os
import shutil

# Toolchains options
ARCH       = 'arm'
CPU        = 'cortex-m0plus'
CROSS_TOOL = 'gcc'

PLATFORM  = 'gcc'
EXEC_PATH = os.getenv('RTT_EXEC_PATH', '')
if not EXEC_PATH:
    gcc_bin = shutil.which('arm-none-eabi-gcc')
    if gcc_bin:
        EXEC_PATH = os.path.dirname(gcc_bin)

BUILD = 'release'

PREFIX  = 'arm-none-eabi-'
CC      = PREFIX + 'gcc'
CXX     = PREFIX + 'g++'
AS      = PREFIX + 'gcc'
AR      = PREFIX + 'ar'
LINK    = PREFIX + 'gcc'
TARGET_EXT = 'elf'
SIZE    = PREFIX + 'size'
OBJDUMP = PREFIX + 'objdump'
OBJCOPY = PREFIX + 'objcopy'

DEVICE  = ' -mcpu=' + CPU + ' -mthumb -mfloat-abi=soft -ffunction-sections -fdata-sections'
CFLAGS  = DEVICE + ' -DHC32L19X -DHC32L19xPxxx -Wall'
AFLAGS  = ' -c' + DEVICE + ' -x assembler-with-cpp'
LFLAGS  = DEVICE + ' --specs=nano.specs --specs=nosys.specs -Wl,--gc-sections,-Map=rtthread_hc32l19x.map,-cref,-u,Reset_Handler -T libraries/ldscripts/HC32L196PC_GCC_RTT.ld'
CPATH   = ''
LPATH   = ''

if BUILD == 'debug':
    CFLAGS += ' -O0 -gdwarf-2 -g'
    AFLAGS += ' -gdwarf-2'
else:
    CFLAGS += ' -Os'

CXXFLAGS = CFLAGS
POST_ACTION = (
    OBJCOPY + ' -O ihex $TARGET rtthread_hc32l19x.hex\n'
    + OBJCOPY + ' -O binary $TARGET rtthread_hc32l19x.bin\n'
    + SIZE + ' $TARGET\n'
)
