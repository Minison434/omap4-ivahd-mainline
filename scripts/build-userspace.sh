#!/bin/sh
# SPDX-License-Identifier: Apache-2.0
# Copyright 2026 Minison434. Made with Claude, an AI model by Anthropic.
#
# Build libmmrpc, libdce, FFmpeg and mpv-mini natively on armv7
# (on the device itself or in an armv7 chroot) and install into PREFIX.
#
# Usage: build-userspace.sh SRC PREFIX
#   SRC     directory with the four source checkouts, at the commits listed in
#           THIRD-PARTY.md: ti-libmmrpc, ti-libdce, ffmpeg, mpv-mini
#   PREFIX  install prefix, for example /opt/iva
# JOBS=n sets the number of parallel jobs (default 2: the board has 1 GB RAM).
# Use fresh checkouts: the script patches mpv-mini in place.
#
# The FFmpeg configuration enables --enable-nonfree (GPL code together with
# OpenSSL), so the resulting binaries are for your own use, not for
# redistribution.
set -eu

[ $# -eq 2 ] || { sed -n '5,19p' "$0"; exit 1; }
SRC=$(cd "$1" && pwd)
mkdir -p "$2"
PREFIX=$(cd "$2" && pwd)
JOBS=${JOBS:-2}
REPO=$(cd "$(dirname "$0")/.." && pwd)

export PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig"

echo "== libmmrpc"
# libmmrpc takes the rpmsg_rpc uAPI header from KERNEL_INSTALL_DIR/include/uapi
KHDR=$SRC/khdr
mkdir -p "$KHDR/include/uapi/linux"
cp "$REPO/kernel/rpmsg/include/uapi/linux/rpmsg_rpc.h" "$KHDR/include/uapi/linux/"
cd "$SRC/ti-libmmrpc"
autoreconf -f -i
./configure --prefix="$PREFIX" KERNEL_INSTALL_DIR="$KHDR"
make -j"$JOBS"
make install

echo "== libdce"
cd "$SRC/ti-libdce"
autoreconf -f -i
./configure --prefix="$PREFIX" \
	CFLAGS="-O2 -I$PREFIX/include -DDCE_DEBUG_ENABLE=0 -DDCE_DEBUG_LEVEL=0"
make -j"$JOBS"
make install

echo "== ffmpeg"
PROTOCOLS=file,http,https
DEMUXERS=matroska,mov,flac,mp3,dts,dtshd,ac3,eac3,wav,spdif,hdr,mpegps,mpegts,avi,m4v,mpegvideo,asf,flv,rm,rtmp,swf,srt,ass,vobsub,subviewer1,subviewer,mpsub,microdvd,sami
BSFS=mov2textsub,h264_mp4toannexb,hevc_mp4toannexb,mpeg4_unpack_bframes,mjpeg2jpeg_bsf,pgs_frame_merge_bsf,text2movsub_bsf,truehd_core_bsf,eac3_core_bsf
PARSERS=aac,ac3,dca,flac,av1,h261,h263,h264,hevc,mjpeg,mpegaudio,mpegvideo,mpeg4video,rv30,rv40,vc1,vorbis,vp3,vp8,vp9,dvdsub,hdr
DECODERS=aac,ac3,aic,eac3,dca,truehd,alac,als,flac,flv,h261,h263,h263i,h263p,h264,hevc,mlp,mp1,mp1float,mp2,mp2float,mp3,mp3adu,mp3adufloat,mp3float,mp3on4,mp3on4float,mpegvideo,mpeg1video,mpeg2video,mpeg4,msmpeg4v1,msmpeg4v2,msmpeg4v3,mjpeg,ffv1,dvvideo,pcm_mulaw,adpcm_ima_qt,ralf,rv10,rv20,rv30,rv40,svq1,sqv3,truehd,vc1,vorbis,vp3,vp5,vp6,vp6a,vp6f,vp7,vp8,vp9,webp,wmapro,wmav1,wmav2,wmalossless,wmv1,wmv2,wmv3,theora,ra_144,ra_288,pcm_u16le,pcm_u16be,pcm_s16le,pcm_s16be,pcm_u24le,pcm_u24be,pcm_s24le,pcm_s24be,pcm_u32le,pcm_u32be,pcm_s32le,pcm_s32be,pcm_bluray,pcm_dvd,ass,ccaption,dvdsub,microdvd,movtext,mpl2,pgssub,realtext,srt,subrip,subviewer,subviewer1,text,vplayer,xsub,hdr
cd "$SRC/ffmpeg"
./configure --prefix="$PREFIX" --extra-cflags="-O2" \
	--enable-shared --enable-pthreads --enable-gpl --enable-nonfree \
	--disable-all --disable-bzlib --enable-openssl \
	--enable-avcodec --enable-avdevice --enable-avformat --enable-avutil \
	--enable-swscale --enable-swresample --enable-avfilter \
	--enable-protocol="$PROTOCOLS" --enable-bsf="$BSFS" --enable-filter=fps \
	--enable-demuxer="$DEMUXERS" --enable-muxer=spdif,eac3,ac3,dts,truehd,hdr \
	--enable-parser="$PARSERS" --enable-decoder="$DECODERS" \
	--enable-encoder=eac3,ac3,truehd,hdr \
	--enable-demuxer=hls,mpegts,mov,aac,webvtt \
	--enable-protocol=hls,crypto,tcp,tls,https,http,file \
	--enable-decoder=aac,webvtt --enable-parser=h264,aac \
	--enable-bsf=h264_mp4toannexb,aac_adtstoasc
make -j"$JOBS"
make install

echo "== mpv-mini"
cd "$SRC/mpv-mini/src"
for p in "$REPO"/mpv-mini/patches/*.patch; do
	patch -p1 < "$p"
done
D=$SRC/ti-libdce/packages
export CPATH="$PREFIX/include:$PREFIX/include/dce:$D/codec_engine:$D/ivahd_codecs:$D/xdais:$D/xdctools:$D/framework_components:/usr/include/libdrm:/usr/include/lua5.1"
export LIBRARY_PATH="$PREFIX/lib"
export LD_RUN_PATH="$PREFIX/lib"
./configure --prefix="$PREFIX" --confdir=/etc/mpv --drm=yes --drm-omap=yes --omap-dce=yes
# GCC 15 no longer zeroes whole unions for {0}; without the flag mpv crashed.
sed -i 's/-std=c11 /-std=c11 -fzero-init-padding-bits=unions -DNDEBUG /' config.mak
grep -q fzero-init-padding-bits config.mak
make -j"$JOBS" DCE_INCLUDES="$PREFIX/include/dce"
make install DCE_INCLUDES="$PREFIX/include/dce"

echo "DONE: $PREFIX/bin/mpv"
