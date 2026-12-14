! Pump curves and operating point (Fortran 2008, C-bound).
module pump_curves
  use, intrinsic :: iso_c_binding, only: c_double, c_int
  implicit none
  private
  public :: pump_head, pump_efficiency, system_head, operating_point

contains

  ! H = h0 - a*Q - b*Q**2
  pure function pump_head(q, h0, a, b) result(h) bind(C, name="hydro_pump_head")
    real(c_double), value, intent(in) :: q, h0, a, b
    real(c_double) :: h
    h = h0 - a*q - b*q*q
  end function pump_head

  ! eta = eta_max*(1 - ((Q - q_bep)/q_bep)**2), clamped to >= 0
  pure function pump_efficiency(q, q_bep, eta_max) result(eta) &
      bind(C, name="hydro_pump_efficiency")
    real(c_double), value, intent(in) :: q, q_bep, eta_max
    real(c_double) :: eta
    if (q_bep <= 0.0_c_double) then
      eta = 0.0_c_double
    else
      eta = max(0.0_c_double, eta_max*(1.0_c_double - ((q - q_bep)/q_bep)**2))
    end if
  end function pump_efficiency

  ! Static system curve: H = h_static + k*Q**2
  pure function system_head(q, h_static, k) result(h) &
      bind(C, name="hydro_system_head")
    real(c_double), value, intent(in) :: q, h_static, k
    real(c_double) :: h
    h = h_static + k*q*q
  end function system_head

  ! Bisection on pump_head - system_head over [0, q_max].
  ! Returns 0 on success, 1 on invalid arguments, 2 if no root is bracketed.
  function operating_point(h0, a, b, h_static, k, q_max, tol, q_op) result(status) &
      bind(C, name="hydro_operating_point")
    real(c_double), value, intent(in) :: h0, a, b, h_static, k, q_max, tol
    real(c_double), intent(out) :: q_op
    integer(c_int) :: status
    real(c_double) :: lo, hi, mid, flo, fmid
    integer :: i
    q_op = 0.0_c_double
    if (.not. (q_max > 0.0_c_double .and. tol > 0.0_c_double)) then
      status = 1_c_int
      return
    end if
    lo = 0.0_c_double
    hi = q_max
    flo = pump_head(lo, h0, a, b) - system_head(lo, h_static, k)
    if (flo < 0.0_c_double .or. &
        pump_head(hi, h0, a, b) - system_head(hi, h_static, k) > 0.0_c_double) then
      status = 2_c_int
      return
    end if
    do i = 1, 200
      if (hi - lo < tol) exit
      mid = 0.5_c_double*(lo + hi)
      fmid = pump_head(mid, h0, a, b) - system_head(mid, h_static, k)
      if (fmid > 0.0_c_double) then
        lo = mid
      else
        hi = mid
      end if
    end do
    q_op = 0.5_c_double*(lo + hi)
    status = 0_c_int
  end function operating_point

end module pump_curves
