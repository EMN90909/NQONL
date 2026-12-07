require 'fiddle'
lib = Fiddle.dlopen(File.expand_path('../../build/libnqonl.so', __dir__))
fn = Fiddle::Function.new(lib['nqonl_validate'], [Fiddle::TYPE_VOIDP, Fiddle::TYPE_SIZE_T, Fiddle::TYPE_VOIDP], Fiddle::TYPE_INT)
s = "name=demo version=1.0 private=true"
err = [0, 0].pack('i!Q')
raise 'failed' unless fn.call(s, s.bytesize, err) == 0
puts 'RUBY_NQONL_OK'
