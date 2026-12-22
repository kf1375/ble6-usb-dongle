cmake_minimum_required(VERSION 3.20.0)
list(APPEND BOARD_ROOT ${CMAKE_CURRENT_SOURCE_DIR})
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(ble6_dongle)

target_sources(app PRIVATE src/identity.c)
if(CONFIG_USBD_BT_HCI)
  target_sources(app PRIVATE src/main.c)
elseif(CONFIG_BT_HCI_RAW_H4_ENABLE)
  # Reuse the pinned SDK's interrupt-driven H:4 transport on the DK.
  target_sources(app PRIVATE ${ZEPHYR_BASE}/samples/bluetooth/hci_uart/src/main.c)
else()
  message(FATAL_ERROR "Select a supported USB or H:4 board configuration")
endif()

# Keep the dual-PHY scan compatibility fallback local to this application.
target_sources(app PRIVATE src/scan.c)
zephyr_link_libraries(-Wl,--wrap=sdc_hci_cmd_le_set_ext_scan_params)
