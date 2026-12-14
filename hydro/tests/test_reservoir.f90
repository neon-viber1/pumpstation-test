program test_reservoir
  use, intrinsic :: iso_c_binding, only: c_double, c_int, c_size_t
  use reservoir
  implicit none
  real(c_double) :: qin(5), qout(5), out(5)
  integer(c_int) :: st
  integer :: i
  logical :: ok

  qout = 0.0_c_double
  qin = 0.5_c_double
  st = forecast_levels(qin, qout, 5_c_size_t, 1.0_c_double, 10.0_c_double, &
                       100.0_c_double, 10.0_c_double, out)
  ok = st == 0
  do i = 1, 5
    ok = ok .and. abs(out(i) - (1.0_c_double + 0.5_c_double*i)) < 1e-9_c_double
  end do
  call check(ok, "linear rise")

  qin = 0.4_c_double
  qout = 0.4_c_double
  st = forecast_levels(qin, qout, 5_c_size_t, 2.0_c_double, 10.0_c_double, &
                       100.0_c_double, 10.0_c_double, out)
  call check(st == 0 .and. all(abs(out - 2.0_c_double) < 1e-9_c_double), "balanced")

  qin = 0.0_c_double
  qout = 1.0_c_double
  st = forecast_levels(qin, qout, 4_c_size_t, 0.5_c_double, 10.0_c_double, &
                       100.0_c_double, 10.0_c_double, out)
  call check(st == 0 .and. all(abs(out(1:4)) < 1e-12_c_double), "empty clamp")

  qin = 1.0_c_double
  qout = 0.0_c_double
  st = forecast_levels(qin, qout, 4_c_size_t, 4.0_c_double, 10.0_c_double, &
                       5.0_c_double, 10.0_c_double, out)
  call check(st == 0 .and. all(abs(out(1:4) - 5.0_c_double) < 1e-9_c_double), "overflow clamp")

  out = -1.0_c_double
  st = forecast_levels(qin, qout, 4_c_size_t, 4.0_c_double, 0.0_c_double, &
                       5.0_c_double, 10.0_c_double, out)
  call check(st /= 0 .and. all(abs(out + 1.0_c_double) < 1e-12_c_double), "invalid area")
contains
  subroutine check(cond, name)
    logical, intent(in) :: cond
    character(*), intent(in) :: name
    if (.not. cond) then
      print *, "FAIL: ", name
      error stop 1
    end if
  end subroutine check
end program test_reservoir
