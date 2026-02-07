# Additional clean files
cmake_minimum_required(VERSION 3.16)

if("${CONFIG}" STREQUAL "" OR "${CONFIG}" STREQUAL "")
  file(REMOVE_RECURSE
  "E:\\RTL\\xtermhome\\AES-128\\AES-128_SoC\\aes\\zynq_fsbl\\zynq_fsbl_bsp\\include\\diskio.h"
  "E:\\RTL\\xtermhome\\AES-128\\AES-128_SoC\\aes\\zynq_fsbl\\zynq_fsbl_bsp\\include\\ff.h"
  "E:\\RTL\\xtermhome\\AES-128\\AES-128_SoC\\aes\\zynq_fsbl\\zynq_fsbl_bsp\\include\\ffconf.h"
  "E:\\RTL\\xtermhome\\AES-128\\AES-128_SoC\\aes\\zynq_fsbl\\zynq_fsbl_bsp\\include\\sleep.h"
  "E:\\RTL\\xtermhome\\AES-128\\AES-128_SoC\\aes\\zynq_fsbl\\zynq_fsbl_bsp\\include\\xilffs.h"
  "E:\\RTL\\xtermhome\\AES-128\\AES-128_SoC\\aes\\zynq_fsbl\\zynq_fsbl_bsp\\include\\xilffs_config.h"
  "E:\\RTL\\xtermhome\\AES-128\\AES-128_SoC\\aes\\zynq_fsbl\\zynq_fsbl_bsp\\include\\xilrsa.h"
  "E:\\RTL\\xtermhome\\AES-128\\AES-128_SoC\\aes\\zynq_fsbl\\zynq_fsbl_bsp\\include\\xiltimer.h"
  "E:\\RTL\\xtermhome\\AES-128\\AES-128_SoC\\aes\\zynq_fsbl\\zynq_fsbl_bsp\\include\\xtimer_config.h"
  "E:\\RTL\\xtermhome\\AES-128\\AES-128_SoC\\aes\\zynq_fsbl\\zynq_fsbl_bsp\\lib\\libxilffs.a"
  "E:\\RTL\\xtermhome\\AES-128\\AES-128_SoC\\aes\\zynq_fsbl\\zynq_fsbl_bsp\\lib\\libxilrsa.a"
  "E:\\RTL\\xtermhome\\AES-128\\AES-128_SoC\\aes\\zynq_fsbl\\zynq_fsbl_bsp\\lib\\libxiltimer.a"
  )
endif()
