cmake_minimum_required(VERSION 3.25)

set(COMMIT 6927e3f720516e33929f0361d564a2c075f4b3d2)
set(HASH b7001eaeea8254bd44773bcd247e78696d94169388fbb2a1800fc69434e777d9)

file(DOWNLOAD "https://raw.githubusercontent.com/KhronosGroup/glTF-Sample-Assets/${COMMIT}/Models/CesiumMan/glTF-Binary/CesiumMan.glb"
        "${CMAKE_CURRENT_LIST_DIR}/Assets/Models/CesiumMan.glb" EXPECTED_HASH SHA256=${HASH})
message("The models of Night Shift are ready")
