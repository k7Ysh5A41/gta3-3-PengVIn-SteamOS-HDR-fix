#!/usr/bin/env bash
# FFmpeg 7.1.6 LGPL, Linux x86_64, no source changes.
# Build dependencies: gcc make pkg-config nasm libva-dev libpulse-dev.
set -eu
cd "$(dirname "$0")"
echo "d1406dea139dba8b99409d78222272fe25fe30cc5dad7e11c70874f45e4ed17f  ffmpeg_7.1.6.orig.tar.xz" | sha256sum -c -
test -d ffmpeg-7.1.6 || tar -xf ffmpeg_7.1.6.orig.tar.xz
mkdir -p build
cd build
../ffmpeg-7.1.6/configure --disable-autodetect --disable-network --disable-everything \
 --disable-ffplay --disable-doc --disable-debug \
 --enable-pthreads --enable-vaapi --enable-libpulse \
 --enable-ffmpeg --enable-ffprobe --enable-protocol=file,pipe,fd \
 --enable-encoder=hevc_vaapi,aac,rawvideo,pcm_s16le,wrapped_avframe \
 --enable-decoder=hevc,rawvideo,aac,pcm_s16le,pcm_f32le,wrapped_avframe \
 --enable-muxer=matroska,null,rawvideo,hevc --enable-demuxer=matroska,rawvideo,hevc \
 --enable-parser=aac,hevc --enable-bsf=hevc_metadata,hevc_mp4toannexb,extract_extradata \
 --enable-indev=lavfi,pulse --enable-filter=color,format,hwupload,hwdownload,aresample,aformat,scale,anullsrc,sine,setpts,asetpts,anull,null,fps,trim,atrim,buffer,buffersink,abuffer,abuffersink
make -j"${JOBS:-4}" ffmpeg ffprobe
