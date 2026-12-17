# SPDX-License-Identifier: GPL-3.0-only
# fm1.screen~ (the Max SDK's pattern: the folder's name is the object's)
include(${C74_SDK_BASE}/script/max-pretarget.cmake)

include_directories(
    "${MAX_SDK_INCLUDES}"
    "${MAX_SDK_MSP_INCLUDES}"
    "${MAX_SDK_JIT_INCLUDES}"
)

add_library(${PROJECT_NAME} MODULE fm1.screen~.c fm1screen_decode.c fm1screen_decode.h)

include(${C74_SDK_BASE}/script/max-posttarget.cmake)

if (APPLE)   # an ad-hoc signature, so Apple silicon Macs load it (the SDK's README)
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND codesign --force --deep -s - "$<TARGET_BUNDLE_DIR:${PROJECT_NAME}>"
        COMMENT "ad-hoc signing")
endif ()
