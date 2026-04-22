# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(deom_ble)

# Add include directories
target_include_directories(app PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# MCUBoot bootutil include (for OTA health check)
if(CONFIG_BOOTLOADER_MCUBOOT)
    target_include_directories(app PRIVATE
        ${ZEPHYR_MCUBOOT_MODULE_DIR}/boot/bootutil/include
        ${ZEPHYR_MCUBOOT_MODULE_DIR}/boot/zephyr/include
    )
endif()

# ============================================================================
# ENT Layer - 入口层 (1)
# ============================================================================
target_sources(app PRIVATE
    src/01_ent/ent_main.c
)

# ============================================================================
# APP Layer - 应用层 (2)
# ============================================================================
target_sources(app PRIVATE
    src/02_app/app_init.c
    src/02_app/app_ecg_monitor.c
)

# ============================================================================
# SRV Layer - 服务层 (3)
# ============================================================================
target_sources(app PRIVATE
    src/03_srv/srv_init.c
    src/03_srv/svc_ecg_acq.c
    src/03_srv/svc_ecg_ble.c
    src/03_srv/svc_storage.c
)

# ============================================================================
# DRV Layer - 设备驱动层 (4)
# ============================================================================
target_sources(app PRIVATE
    src/04_drv/drv_init.c
    src/04_drv/drv_board.c
    src/04_drv/drv_lh00191.c
    src/04_drv/drv_ble.c
    src/04_drv/drv_storage.c
    src/04_drv/drv_gpio.c
    src/04_drv/drv_ws2812.c
)

# ============================================================================
# HAL Layer - 硬件抽象层 (5)
# ============================================================================
target_sources(app PRIVATE
    src/05_hal/hal_gpio_zephyr.c
    src/05_hal/hal_spi_zephyr.c
    src/05_hal/hal_i2c_zephyr.c
    src/05_hal/hal_ble_zephyr.c
    src/05_hal/hal_storage_zephyr.c
)
