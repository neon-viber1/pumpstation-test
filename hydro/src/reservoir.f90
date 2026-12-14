! Reservoir level forecast (Fortran 2008, C-bound).
module reservoir
  use, intrinsic :: iso_c_binding, only: c_double, c_int, c_size_t
  implicit none
  private
  public :: forecast_levels

contains

  ! Explicit-Euler mass balance: level(i) = level(i-1) + (inflow(i)-outflow(i))*dt/area.
  ! Units: levels and height in m, area in m2, flows in m3/s, dt in s.
  ! inflow, outflow and out have n elements; out(i) is the level after step i.
  ! The level is clamped to [0, height] at every step; level0 is clamped too.
  ! Returns 0 on success, 1 for invalid arguments (area <= 0, height < 0,
  ! dt < 0); out is not written in that case.
  function forecast_levels(inflow, outflow, n, level0, area, height, dt, out) &
      result(status) bind(C, name="hydro_forecast_levels")
    real(c_double), intent(in) :: inflow(*), outflow(*)
    integer(c_size_t), value, intent(in) :: n
    real(c_double), value, intent(in) :: level0, area, height, dt
    real(c_double), intent(out) :: out(*)
    integer(c_int) :: status
    real(c_double) :: level
    integer(c_size_t) :: i

    if (.not. (area > 0.0_c_double) .or. .not. (height >= 0.0_c_double) &
        .or. .not. (dt >= 0.0_c_double)) then
      status = 1_c_int
      return
    end if
    status = 0_c_int
    level = min(max(level0, 0.0_c_double), height)
    do i = 1_c_size_t, n
      level = level + (inflow(i) - outflow(i))*dt/area
      level = min(max(level, 0.0_c_double), height)
      out(i) = level
    end do
  end function forecast_levels

end module reservoir
