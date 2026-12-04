cmake = find_program('cmake', required: false)
if cmake.found()
  test('cmake-version', cmake,
    args: [
      '-DVERSION_FILE=' + cmake_version_path,
      '-DHB_VERSION=' + meson.project_version(),
      '-DPOINTER_SIZE=' + cpp.sizeof('void *').to_string(),
      '-P', files('cmake-version.cmake'),
    ],
    suite: 'cmake',
  )
endif

subdir('api')
subdir('fuzzing')
subdir('threads')
if not get_option('utilities').disabled()
subdir('subset')
subdir('shape')
subdir('vector')
endif
