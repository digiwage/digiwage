package=miniupnpc
$(package)_version=2.3.5
$(package)_download_path=https://miniupnp.tuxfamily.org/files/
$(package)_file_name=$(package)-$($(package)_version).tar.gz
$(package)_sha256_hash=b9a1e57233216c5f62572de6d628e73e910f50cdb71e9c0eb89b169ce154d256
$(package)_patches=privacy-and-winnt.patch

# Next time this package is updated, ensure that _WIN32_WINNT is still properly set.
# See discussion in https://github.com/bitcoin/bitcoin/pull/25964.
define $(package)_set_vars
$(package)_build_opts=CC="$($(package)_cc)"
$(package)_build_opts_darwin=LIBTOOL="$($(package)_libtool)"
$(package)_build_opts_mingw32=-f Makefile.mingw CFLAGS="$($(package)_cflags)"
$(package)_build_env+=CFLAGS="$($(package)_cflags) $($(package)_cppflags)" AR="$($(package)_ar)"
endef

define $(package)_preprocess_cmds
  patch -p1 -f -F 0 -i $($(package)_patch_dir)/privacy-and-winnt.patch
endef

define $(package)_build_cmds
	$(MAKE) $(if $(filter mingw32,$(host_os)),libminiupnpc.a,build/libminiupnpc.a) $($(package)_build_opts)
endef

define $(package)_stage_cmds
	mkdir -p $($(package)_staging_prefix_dir)/include/miniupnpc $($(package)_staging_prefix_dir)/lib &&\
	install include/*.h $($(package)_staging_prefix_dir)/include/miniupnpc &&\
	install $(if $(filter mingw32,$(host_os)),libminiupnpc.a,build/libminiupnpc.a) $($(package)_staging_prefix_dir)/lib
endef
