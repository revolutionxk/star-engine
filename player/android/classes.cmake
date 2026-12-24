target_link_options(${PLAYER_NAME} PRIVATE "-Wl,-u,JNI_OnLoad" "-Wl,--no-undefined")

find_package(Java 17 REQUIRED COMPONENTS Development)
file(GLOB ANDROID_BUILD_TOOLS "${ANDROID_NDK}/../../build-tools/*")
file(GLOB ANDROID_PLATFORMS "${ANDROID_NDK}/../../platforms/android-*/android.jar")
list(SORT ANDROID_BUILD_TOOLS COMPARE NATURAL)
list(SORT ANDROID_PLATFORMS COMPARE NATURAL)
list(POP_BACK ANDROID_BUILD_TOOLS BUILD_TOOLS)
list(POP_BACK ANDROID_PLATFORMS ANDROID_JAR)
if (NOT BUILD_TOOLS OR NOT ANDROID_JAR)
    message(FATAL_ERROR "The Android SDK needs a platform and the build tools")
endif ()

file(GLOB_RECURSE JAVA_FILES CONFIGURE_DEPENDS
        "${sdl3_SOURCE_DIR}/android-project/app/src/main/java/*.java"
        "${CMAKE_CURRENT_SOURCE_DIR}/android/*.java"
)
set(CLASSES_DIR "${CMAKE_CURRENT_BINARY_DIR}/classes")
set(CLASSES_JAR "${CMAKE_CURRENT_BINARY_DIR}/classes.jar")
add_custom_command(
        OUTPUT "${PLAYERS_DIR}/android/classes.dex"
        COMMAND ${CMAKE_COMMAND} -E rm -rf "${CLASSES_DIR}"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CLASSES_DIR}" "${PLAYERS_DIR}/android"
        COMMAND "${Java_JAVAC_EXECUTABLE}" --release 17 -nowarn -Xlint:-options -classpath "${ANDROID_JAR}"
                -d "${CLASSES_DIR}" ${JAVA_FILES}
        COMMAND "${Java_JAR_EXECUTABLE}" --create --file "${CLASSES_JAR}" -C "${CLASSES_DIR}" .
        COMMAND "${Java_JAVA_EXECUTABLE}" -cp "${BUILD_TOOLS}/lib/d8.jar" com.android.tools.r8.D8 --release
                --min-api 29 --lib "${ANDROID_JAR}" --output "${PLAYERS_DIR}/android" "${CLASSES_JAR}"
                "${PLAYER_RUNTIME_DIR}/libSystem.Security.Cryptography.Native.Android.dex"
        DEPENDS ${JAVA_FILES} "${PLAYER_RUNTIME_DIR}/LICENSE.TXT"
        COMMENT "Building the Java side of the player"
        VERBATIM
)
add_custom_target(android_classes DEPENDS "${PLAYERS_DIR}/android/classes.dex")
add_dependencies(android_classes star_managed)
add_dependencies(${PLAYER_NAME} android_classes)
