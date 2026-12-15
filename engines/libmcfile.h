/*
 * Copyright (c)2020 System Fabric Works, Inc. All Rights Reserved.
 * mailto:info@systemfabricworks.com
 *
 * License: GPLv2, see COPYING.
 *
 * libmcfile header
 *
 */
/*
2026 - Modified by MetaX Integrated Circuits (Shanghai) Co., Ltd. All Rights Reserved.
*/

#ifdef __cplusplus
extern "C" {
#endif
	void __dprint(int type, const char *str, ...);
    ssize_t log_err(const char *format, ...);
	ssize_t log_info(const char *format, ...);
	void register_ioengine(struct ioengine_ops *);
	void unregister_ioengine(struct ioengine_ops *);
	void fio_gettime(struct timespec *, void *);
	void io_u_queued(struct thread_data *, struct io_u *);
	void io_u_mark_complete(struct thread_data *, unsigned int);
	void io_u_mark_submit(struct thread_data *, unsigned int);
	int do_io_u_sync(const struct thread_data *, struct io_u *);
	int do_io_u_trim(struct thread_data *, struct io_u *);
#ifdef __cplusplus
}
#endif

#include "../fio.h"
#include "../lib/pow2.h"
#include "../lib/memalign.h"
#include "../optgroup.h"

#define ALIGNED_4KB(v) (((v) & 0x0fff) == 0)

#define LOGGED_BUFLEN_NOT_ALIGNED     0x01
#define LOGGED_GPU_OFFSET_NOT_ALIGNED 0x02
#define GPU_ID_SEP ":"

enum {
	IO_MCFILE_MODE0 = 0,
	IO_MCFILE_MODE1 = 1,
	IO_POSIX        = 2
};

enum {
	MCFILE_API_BATCH = 0,
	MCFILE_API_ASYNC = 1
};

struct libmcfile_options {
	struct thread_data *td;
	char               *gpu_ids;       /* colon-separated list of GPU ids, one per job */
	void               *cu_mem_ptr;    /* GPU memory */
	void               *junk_buf;      /* buffer to simulate mcMemcpy with posix I/O write */
	int                 my_gpu_id;     /* GPU id to use for this job */
	unsigned int        maca_io;       /* Type of I/O to use with MACA */
	size_t              total_mem;     /* size for cu_mem_ptr (and junk_buf if necessary) */
	int                 logged;        /* bitmask of log messages that have been output, prevent flood */
    unsigned int        api;           /* selected mcFile API path for batch or async */
};

static struct fio_option options[] = {
	{
		.name	  = "gpu_dev_ids",
		.lname	  = "libmcfile engine gpu dev ids",
		.type	  = FIO_OPT_STR_STORE,
		.off1	  = offsetof(struct libmcfile_options, gpu_ids),
		.help	  = "GPU IDs, one per subjob, separated by " GPU_ID_SEP,
		.category = FIO_OPT_C_ENGINE,
		.group	  = FIO_OPT_G_LIBMCFILE,
	},
	{
		.name	  = "maca_io",
		.lname	  = "libmcfile maca io",
		.type	  = FIO_OPT_STR,
		.off1	  = offsetof(struct libmcfile_options, maca_io),
		.help	  = "Type of I/O to use with MACA",
		.def      = "mcfile",
		.posval   = {
			          { .ival = "mcfile_mode0",
			            .oval = IO_MCFILE_MODE0,
			            .help = "libmcfile metax"
			          },
					  { .ival = "mcfile_mode1",
			            .oval = IO_MCFILE_MODE1,
			            .help = "libmcfile metax-fs metax"
			          },
			          { .ival = "posix",
			            .oval = IO_POSIX,
			            .help = "POSIX I/O"
			          }
		            },
		.category = FIO_OPT_C_ENGINE,
		.group	  = FIO_OPT_G_LIBMCFILE,
	},
    {
		.name	  = "api_type",
		.lname	  = "mcfile API type",
		.type	  = FIO_OPT_STR,
		.off1	  = offsetof(struct libmcfile_options, api),
		.help	  = "Select mcFile API: batch or async",
		.def	  = "batch",
		.posval	  = {
			          { .ival = "batch",
						.oval = MCFILE_API_BATCH
					  },
			          { .ival = "async",
						.oval = MCFILE_API_ASYNC
					  }
            		},
		.category = FIO_OPT_C_ENGINE,
		.group	  = FIO_OPT_G_LIBMCFILE,
	},
	{
		.name	 = NULL,
	},
};
