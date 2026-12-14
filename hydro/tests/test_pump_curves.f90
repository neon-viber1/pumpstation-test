program test_pump_curves
  use, intrinsic :: iso_c_binding, only: c_double, c_int
  use pump_curves
  implicit none
  real(c_double) :: q, expected
  integer(c_int) :: st

  call check(abs(pump_head(2.0_c_double, 50.0_c_double, 2.0_c_double, 1.0_c_double) - 42.0_c_double) < 1e-12_c_double, "pump_head")
  call check(abs(system_head(2.0_c_double, 10.0_c_double, 3.0_c_double) - 22.0_c_double) < 1e-12_c_double, "system_head")
  call check(abs(pump_efficiency(4.0_c_double, 4.0_c_double, 0.8_c_double) - 0.8_c_double) < 1e-12_c_double, "eta at bep")
  call check(abs(pump_efficiency(8.0_c_double, 4.0_c_double, 0.8_c_double)) < 1e-12_c_double, "eta at 2*bep")
  call check(abs(pump_efficiency(12.0_c_double, 4.0_c_double, 0.8_c_double)) < 1e-12_c_double, "eta clamped")

  expected = (-1.0_c_double + sqrt(161.0_c_double))/4.0_c_double
  st = operating_point(50.0_c_double, 2.0_c_double, 1.0_c_double, 10.0_c_double, &
                       3.0_c_double, 10.0_c_double, 1e-12_c_double, q)
  call check(st == 0, "operating status")
  call check(abs(q - expected) < 1e-6_c_double, "operating point value")

  st = operating_point(50.0_c_double, 2.0_c_double, 1.0_c_double, 100.0_c_double, &
                       3.0_c_double, 10.0_c_double, 1e-12_c_double, q)
  call check(st /= 0, "no intersection")
  st = operating_point(50.0_c_double, 2.0_c_double, 1.0_c_double, 10.0_c_double, &
                       3.0_c_double, 10.0_c_double, 0.0_c_double, q)
  call check(st /= 0, "invalid tol")
contains
  subroutine check(ok, name)
    logical, intent(in) :: ok
    character(*), intent(in) :: name
    if (.not. ok) then
      print *, "FAIL: ", name
      error stop 1
    end if
  end subroutine check
end program test_pump_curves
