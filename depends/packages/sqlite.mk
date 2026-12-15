package=sqlite
$(package)_version=3550000
$(package)_download_path=https://www.sqlite.org/2026/
$(package)_file_name=sqlite-autoconf-$($(package)_version).tar.gz
$(package)_sha256_hash=1d9c4569215c99f8e8e1c4a8aa405a89105de45bb1ce010a6bfba9dfa74049e8

define $(package)_set_vars
$(package)_cppflags_mingw32+=-D_WIN32_WINNT=0x0601 -DWINVER=0x0601
$(package)_config_opts=--disable-shared --disable-readline --enable-static --disable-load-extension
$(package)_config_opts+= --disable-rtree --disable-fts4 --disable-fts5
$(package)_cflags_linux+=-fPIC
$(package)_cflags_freebsd+=-fPIC
$(package)_cflags_netbsd+=-fPIC
$(package)_cflags_openbsd+=-fPIC
$(package)_config_opts_debug=--enable-debug
$(package)_cflags+=-DSQLITE_DQS=0 -DSQLITE_DEFAULT_MEMSTATUS=0 -DSQLITE_OMIT_DEPRECATED
$(package)_cflags+=-DSQLITE_OMIT_SHARED_CACHE -DSQLITE_OMIT_JSON -DSQLITE_LIKE_DOESNT_MATCH_BLOBS
$(package)_cflags+=-DSQLITE_OMIT_DECLTYPE -DSQLITE_OMIT_PROGRESS_CALLBACK -DSQLITE_OMIT_AUTOINIT
endef

define $(package)_preprocess_cmds
  test -f configure && test -f Makefile.in
endef

define $(package)_config_cmds
  $($(package)_autoconf)
endef

define $(package)_build_cmds
  $(MAKE) libsqlite3.a
endef

define $(package)_stage_cmds
  $(MAKE) DESTDIR=$($(package)_staging_dir) install-lib install-headers install-pc
endef

define $(package)_postprocess_cmds
  test -f lib/libsqlite3.a && test -f include/sqlite3.h && test -f lib/pkgconfig/sqlite3.pc
endef
