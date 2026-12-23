# Read-ahead from the SD card

Reads from the SD card of a retail Wii U stall for 150-450 ms every few hundred
KB, even when a file is read sequentially. Movies and voice lines are read on the
main thread, so the picture freezes during each stall.

`backends/fs/posix/wiiu-read-ahead.cpp` wraps read streams of files over 8 MB.
Once 128 KB have been read sequentially, a thread reads up to 4 MB ahead.

* It is off by default. `GrimEngine` and `TetraedgeEngine` turn it on while they
  run, so other engines keep the plain streams. Streams opened while it is on
  also use a 64 KB stdio buffer instead of newlib's 1 KB.
* At most four streams have a thread at the same time (16 MB of buffers).
  Others read directly.
* If the thread cannot open the file or a read fails, it marks itself as finished
  on every way out. The stream then stops it and continues with direct reads,
  which report a real error to the caller. The reader never waits for a thread
  that has ended.
* Closing a stream stops and joins its thread first. The engines close their
  streams before the ScummVM backend shuts down.
