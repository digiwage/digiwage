packages:=boost openssl libevent gmp

qt_native_packages = native_protobuf
qt_packages = qrencode protobuf zlib

qt_linux_packages:=qt expat dbus libxcb xcb_proto libXau xproto freetype fontconfig libX11 xextproto libXext xtrans

qt_darwin_packages=qt
qt_mingw32_packages=qt

wallet_packages=bdb

zmq_packages=zeromq

upnp_packages=miniupnpc

ifeq ($(V2_NATIVE_MACOS),1)
darwin_packages = protobuf qrencode
darwin_native_packages = native_protobuf
else
darwin_native_packages = native_biplist native_ds_store native_mac_alias
endif

ifneq ($(build_os),darwin)
darwin_native_packages += native_cctools native_cdrkit native_libdmg-hfsplus
endif
