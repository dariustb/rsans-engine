# Downloads a Whisper model, run by the build as
#   cmake -DMODEL=<name> -DDESTINATION=<file> -P DownloadWhisperModel.cmake
# from the same place as whisper.cpp's models/download-ggml-model.sh. It's
# written to a temporary file first, so a failed or interrupted download leaves
# no model behind.

set(source "https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-${MODEL}.bin")

# SHA-1 sums from whisper.cpp's models/README.md
set(sha1_base    "465707469ff3a37a2b9b8d8f89f2f99de7299dac")
set(sha1_base.en "137c40403d78fd54d454da0f9bd998f78703390c")

set(partial "${DESTINATION}.part")
set(hashArgs "")
if(DEFINED sha1_${MODEL})
    set(hashArgs EXPECTED_HASH "SHA1=${sha1_${MODEL}}")
endif()

message(STATUS "Downloading Whisper model ${MODEL} (about 142 MiB for base) to ${DESTINATION}")
file(DOWNLOAD "${source}" "${partial}" STATUS status SHOW_PROGRESS ${hashArgs})
list(GET status 0 code)
if(NOT code EQUAL 0)
    file(REMOVE "${partial}")
    list(GET status 1 reason)
    message(FATAL_ERROR "Couldn't download Whisper model ${MODEL}: ${reason}\n"
                        "Configure with -DRSANS_DOWNLOAD_WHISPER_MODEL=OFF to build without it.")
endif()
file(RENAME "${partial}" "${DESTINATION}")
