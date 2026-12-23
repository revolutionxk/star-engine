cmake_minimum_required(VERSION 3.25)

set(COMMIT 6927e3f720516e33929f0361d564a2c075f4b3d2)
set(STUDIO_HASH 469abc5e6035b6c450bae8adbb448f8d1fa7c51d9e384e501516c28352c91b58)

set(ASSETS "${CMAKE_CURRENT_LIST_DIR}/Assets")
set(DOWNLOADS "${CMAKE_CURRENT_LIST_DIR}/Cache/glTF-Sample-Assets")
set(SINGLE_FILES AlphaBlendModeTest BoomBox CesiumMan Fox Lantern MorphStressTest NormalTangentMirrorTest WaterBottle)

function(git)
    execute_process(COMMAND git ${ARGN} WORKING_DIRECTORY "${DOWNLOADS}" COMMAND_ERROR_IS_FATAL ANY)
endfunction()

set(WANTED Models/Sponza/glTF)
foreach (NAME IN LISTS SINGLE_FILES)
    list(APPEND WANTED Models/${NAME}/glTF-Binary)
endforeach ()

if (NOT EXISTS "${DOWNLOADS}/.git")
    file(MAKE_DIRECTORY "${DOWNLOADS}")
    git(init --quiet)
    git(remote add origin https://github.com/KhronosGroup/glTF-Sample-Assets.git)
endif ()
git(fetch --quiet --depth 1 --filter=blob:none origin ${COMMIT})
git(sparse-checkout set --no-cone ${WANTED})
git(-c advice.detachedHead=false checkout --quiet ${COMMIT})

file(COPY "${DOWNLOADS}/Models/Sponza/glTF/" DESTINATION "${ASSETS}/Models/Sponza")
foreach (NAME IN LISTS SINGLE_FILES)
    file(COPY "${DOWNLOADS}/Models/${NAME}/glTF-Binary/${NAME}.glb" DESTINATION "${ASSETS}/Models")
endforeach ()

file(DOWNLOAD https://dl.polyhaven.org/file/ph-assets/HDRIs/hdr/1k/brown_photostudio_02_1k.hdr
        "${ASSETS}/Environments/Studio.hdr" EXPECTED_HASH SHA256=${STUDIO_HASH})

file(REMOVE_RECURSE "${DOWNLOADS}")
message("The models of the showcase are ready")
