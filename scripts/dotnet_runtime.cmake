cmake_minimum_required(VERSION 3.29)

set(VERSION 11.0.1)
set(HASH_osx-arm64 776714bd54b9a3c3fc1c9a219bc58dee00bb3255e5cf7e03efdd6ddeff5866ae)
set(HASH_win-x64 1078cb1b159bb7936fd5671ec9ff73f9352f55efb74a49c4672391f7167e9746)
set(HASH_linux-x64 8459464fb17239f1ed5fa9e32e340afef055f9615da9a70d84b3fe97a17c791f)

set(PACKAGE "microsoft.netcore.app.runtime.${SYSTEM}")
set(WORK "${DESTINATION}.partial")
file(REMOVE_RECURSE "${WORK}" "${DESTINATION}")
file(DOWNLOAD "https://api.nuget.org/v3-flatcontainer/${PACKAGE}/${VERSION}/${PACKAGE}.${VERSION}.nupkg"
        "${WORK}/runtime.zip" EXPECTED_HASH SHA256=${HASH_${SYSTEM}})
file(ARCHIVE_EXTRACT INPUT "${WORK}/runtime.zip" DESTINATION "${WORK}/package")

set(FRAMEWORK "${WORK}/dotnet/shared/Microsoft.NETCore.App/${VERSION}")
file(GLOB FILES "${WORK}/package/runtimes/${SYSTEM}/native/*" "${WORK}/package/runtimes/${SYSTEM}/lib/net11.0/*")
list(FILTER FILES EXCLUDE REGEX "/(createdump(\\.exe)?|Microsoft\\.NETCore\\.App\\.runtimeconfig\\.json)$")
file(COPY ${FILES} DESTINATION "${FRAMEWORK}")
file(GLOB HOST "${FRAMEWORK}/*hostfxr.*")
file(COPY ${HOST} DESTINATION "${WORK}/dotnet/host/fxr/${VERSION}")
file(COPY "${WORK}/package/LICENSE.TXT" "${WORK}/package/THIRD-PARTY-NOTICES.TXT" DESTINATION "${WORK}/dotnet")

file(RENAME "${WORK}/dotnet" "${DESTINATION}")
file(REMOVE_RECURSE "${WORK}")
