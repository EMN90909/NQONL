program test_nqonl
  use iso_c_binding
  implicit none
  interface
    integer(c_int32_t) function nqonl_abi_version() bind(C, name="nqonl_abi_version")
      import :: c_int32_t
    end function
  end interface
  if (nqonl_abi_version() /= 1) stop 1
  print *, "FORTRAN_NQONL_OK"
end program
