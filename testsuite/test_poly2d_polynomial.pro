pro poly2d_check_image, errors, actual, expected, label, tolerance=tolerance
  if array_equal(size(actual), size(expected)) then begin
    if n_elements(tolerance) eq 0 then begin
      if array_equal(actual, expected) then return
    endif else if min(abs(actual - expected) le tolerance) then return
  endif
  message, label, /continue
  errors++
end

pro poly2d_check_edges, errors, degree
  compile_opt idl2
  image = findgen(5, 4)
  p = fltarr(degree+1, degree+1) & q = p
  p[0,1] = 1 & q[1,0] = 1
  poly2d_check_image, errors, poly_2d(image, p, q), image, 'Identity'
  for mode = 0, 2 do begin
    poly2d_check_image, errors, poly_2d(image,p,q,mode,missing=-99), image, 'Identity with MISSING'
    poly2d_check_image, errors, poly_2d(image,p,q,mode,3,2), image[0:2,0:1], 'Cropped identity'
  endfor

  ; IDL returns the whole nearest pixel when either coordinate is
  ; out of bounds. Coordinates in [size-1, size) are still in bounds.
  p[0,0] = -0.5 & q[0,0] = 0.5
  for mode = 0, 2 do begin
    edge = fltarr(7,5)
    filled = replicate(-99.,7,5)
    for y = 0, 4 do for x = 0, 6 do begin
      edge[x,y] = image[((x-1) > 0) < 4, y < 3]
      if (x ge 1 && x le 5 && y lt 4) then begin
        if mode ne 0 then edge[x,y] = ((x-0.5) < 4) + 5*((y+0.5) < 3)
        filled[x,y] = edge[x,y]
      endif
    endfor
    poly2d_check_image, errors, poly_2d(image,p,q,mode,7,5), edge, 'Enlarged output at edges'
    poly2d_check_image, errors, poly_2d(image,p,q,mode,7,5,missing=-99), filled, 'Missing pixels'
  endfor
end

pro poly2d_check_ulong64, errors, level
  compile_opt idl2
  label = 'Constant ULONG64 ' + strtrim(level,2)
  p = [2.15,0.,0.,0.] & q = [2.1,0.,0.,0.]
  image = replicate(level,8,8)
  poly2d_check_image, errors, poly_2d(image,p,q,2,1,1,cubic=-0.5), [level], label + ' cubic'
  p = [0.5,0.,1.,0.] & q = [0.,1.,0.,0.]
  image = replicate(level,3,2)
  poly2d_check_image, errors, poly_2d(image,p,q,1,2,2), image[0:1,*], label + ' bilinear'
end

pro poly2d_check_integer_pixels, errors
  compile_opt idl2
  ; When one axis is outside the image, take a whole nearest pixel on
  ; both axes, including the final FLOAT rounding on the in-bounds axis.
  image = indgen(5,4)
  p = [3d - 2d^(-50),0d,0d,0d] & q = [-1d,0d,0d,0d]
  for mode=1,2 do begin
    poly2d_check_image, errors, poly_2d(image,p,q,mode,1,1), [3s], 'Nearest column at an edge'
    poly2d_check_image, errors, poly_2d(image,q,p,mode,1,1), [15s], 'Nearest row at an edge'
    poly2d_check_image, errors, poly_2d(image,p,q,mode,1,1,missing=-99), [-99s], 'MISSING at an edge'
  endfor
  p[1] = -1d
  poly2d_check_image, errors, poly_2d(double(image),p,q,2,1,2,cubic=-0.5), $
                      reform([3d,2d],1,2), 'Cubic edge on a mixed map'

  ; At a right angle all three modes must choose exactly the same pixels,
  ; including the clamped bands on the sides of a non-square image.
  image = fix((37L*indgen(64,48)) mod 251)
  for angle=90,270,90 do begin
    nearest = rot(image,angle)
    poly2d_check_image, errors, rot(image,angle,/interp), nearest, 'Bilinear ROT ' + strtrim(angle,2)
    poly2d_check_image, errors, rot(image,angle,cubic=-0.5), nearest, 'Cubic ROT ' + strtrim(angle,2)
  endfor

  ; A 10x zoom with a FLOAT scale must reproduce every source pixel.
  image = byte(11 - indgen(11,2) mod 11)
  p = [0.,0.,0.1,0.] & q = [0.,1.,0.,0.]
  one = poly_2d(image,p,q,1,101,1)
  two = poly_2d(image,p,q,2,101,2,cubic=-0.5)
  poly2d_check_image, errors, one[0:100:10], image[*,0], 'Bilinear FLOAT zoom'
  poly2d_check_image, errors, two[0:100:10,*], image, 'Cubic FLOAT zoom'

  ; Use a large impulse to make the FLOAT step error visible even in
  ; this short strip. Both sides of the peak must use the same 1/3 scale.
  image = lonarr(3,2) & image[1,*] = 1000000000L
  p = [0.,0.,1./3,0.]
  expected = [0L,333333333L,666666666L,1000000000L,666666666L,333333333L,0L]
  poly2d_check_image, errors, poly_2d(image,p,q,1,7,1), expected, 'Uniform FLOAT zoom spacing'

  ; Only a nonzero cubic parameter can overshoot the BYTE range.
  image = byte([[0,255,255,0],[255,0,0,255]])
  p = [1.5d,0d,0d,0d]
  for mode=1,2 do poly2d_check_image, errors, poly_2d(image,p,q,mode,1,2), $
                      reform([255b,0b],1,2), 'BYTE blend at both limits, mode ' + strtrim(mode,2)
  poly2d_check_image, errors, poly_2d(image,p,q,2,1,2,cubic=-0.5), $
                      reform([255b,0b],1,2), 'BYTE cubic clips overshoot'

  ; General DOUBLE maps retain even small fractional offsets. Integer
  ; interpolation truncates toward zero and can differ from nearest by one.
  p = [1d - 2d^(-50),0d,0d,0d] & q = dblarr(4)
  poly2d_check_image, errors, poly_2d(indgen(4,2),p,q,1,1,1), [0s], 'Truncate below an integer pixel'
end

pro poly2d_check_wide_integers, errors
  compile_opt idl2
  ; Adjacent LONG64 and ULONG64 pixels above 2^53 collapse in DOUBLE.
  p = [1.5d,0d,0d,0d] & q = [0.5d,0d,0d,0d]
  base = 2ll^60
  maximum = not 0ull
  for i=0,3 do begin
    case i of
      0: begin
        a = base+1ll & b = base+3ll & middle = base+2ll
        label = 'LONG64 midpoint above 2^60'
      end
      1: begin
        a = -base-2ll & b = -base-3ll & middle = -base-2ll
        label = 'Negative LONG64 midpoint truncated toward zero'
      end
      2: begin
        a = maximum-4ull & b = maximum-2ull & middle = maximum-3ull
        label = 'Midpoint near ULONG64_MAX'
      end
      3: begin
        a = 0ull & b = maximum & middle = 9223372036854775807ull
        label = 'Midpoint across the ULONG64 range'
      end
    endcase
    image = [[a,a,b,b],[a,a,b,b]]
    poly2d_check_image, errors, poly_2d(image,p,q,1,1,1), [middle], label + ' bilinear'
    poly2d_check_image, errors, poly_2d(image,p,q,2,1,1), [middle], label + ' default cubic'
    poly2d_check_image, errors, poly_2d(image,p,q,2,1,1,cubic=-0.5), [middle], label + ' cubic'
  endfor

  ; A real cubic overshoot follows FIX, including the invalid flag.
  saved = !except & !except = 0
  for i=0,2 do begin
    case i of
      0: level = maximum
      1: level = 9223372036854775807ll
      2: level = -9223372036854775807ll - 1ll
    endcase
    image = replicate(level,4,2) & image[0,*] = 0
    over = poly_2d(double(image),p,q,2,1,1,cubic=-0.5)
    expected = fix(over,type=size(image,/type))
    ignored = check_math()
    actual = poly_2d(image,p,q,2,1,1,cubic=-0.5,/tpool_nothread)
    flags = check_math()
    poly2d_check_image, errors, actual, expected, 'Cubic overflow ' + strtrim(i,2)
    poly2d_check_image, errors, long(flags and 128), 128L, 'Cubic overflow flag ' + strtrim(i,2)
  endfor
  !except = saved
end

pro poly2d_check_precision, errors
  compile_opt idl2
  p = [2.15,0.,0.,0.] & q = [2.1,0.,0.,0.]
  foreach level, [1b,127b,255b] do begin
    image = replicate(level,8,8)
    poly2d_check_image, errors, poly_2d(image,p,q,2,1,1,cubic=-0.5), [level], 'Constant BYTE cubic'
  endforeach
  poly2d_check_ulong64, errors, 127ull

  image = indgen(50,2) & p = [-2.9,0.,0.1,0.] & q = [0.,1.,0.,0.]
  one = poly_2d(image,p,q,0,40,1) & two = poly_2d(image,p,q,0,40,2)
  poly2d_check_image, errors, one, two[*,0], 'One-row and multi-row nearest coordinates'
  ; The stored FLOAT coefficients give 1 - 5/2^27 at x=39.
  ; IDL on different platforms selects column zero. The measured ramp
  ; value is 1 - 9*2^(-24), consistent with 39 FLOAT additions.
  poly2d_check_image, errors, one[39], 0s, 'Nearest just below the next column'

  ; GDL precision checks. IDL on different platforms returned zero for
  ; the cubic tail and the last row above 2^24. For ULONG64_MAX the
  ; reported results were 0, 2^63 or ULONG64_MAX, depending on platform.
  defsysv, '!GDL', exists=is_gdl
  if ~is_gdl then return
  poly2d_check_integer_pixels, errors
  poly2d_check_wide_integers, errors
  poly2d_check_ulong64, errors, not 0ull
  ramp = poly_2d(dindgen(50,2),p,q,1,40,2)
  poly2d_check_image, errors, ramp[39,0], 1d - 5d/2d^27, 'Bilinear coordinate at column 39'
  filled = poly_2d(image,p,q,0,40,1,missing=-1)
  poly2d_check_image, errors, filled[39], 0s, 'Nearest with MISSING just below the next column'

  ; With separate rounding, 10 * (-0.1d) rounds to -1 before adding 1.
  ; A fused step leaves a negative residual and selects MISSING.
  image = 10d + dindgen(4,3)
  p = [1d,0d,-0.1d,0d] & q = [0.5d,0d,0d,0d]
  one = poly_2d(image,p,q,1,11,1,missing=-99)
  two = poly_2d(image,p,q,1,11,2,missing=-99)
  poly2d_check_image, errors, one[10], 12d, 'Bilinear at the left edge with MISSING'
  poly2d_check_image, errors, two[10,0], one[10], 'Separable map at the left edge'

  ; The product 0.3d * 10 rounds to 3. Fusing the addition of -2
  ; gives a value just below 1, which truncates to 0 on conversion to LONG.
  image = [[-2L,8L],[-2L,8L]]
  p = [0.3d,0d,0d,0d] & q = dblarr(4)
  poly2d_check_image, errors, poly_2d(image,p,q,1,1,1), [1L], 'LONG bilinear rounding'

  ; In single precision the weight of the next pixel rounds to one.
  image = lonarr(8,8) & image[2,*] = 1000000000L
  p = [2.99995,0.,0.,0.] & q = [2.,0.,0.,0.]
  u = 3d - double(p[0])
  tail = 1d9 * u^2 * (3d - 2d*u)
  poly2d_check_image, errors, poly_2d(image,p,q,2,1,1), [long(tail)], 'LONG default cubic near next pixel'
  poly2d_check_image, errors, poly_2d(double(image),p,q,2,1,1), [tail], $
                      'DOUBLE default cubic near next pixel', tolerance=2d-14
  poly2d_check_image, errors, poly_2d(float(image),p,q,2,1,1), [float(tail)], $
                      'FLOAT default cubic near next pixel', tolerance=1e-6

  ; A DOUBLE coefficient this close to three would round to three in FLOAT.
  u = 2d^(-30)
  p[0] = 2.
  q = [3d - u,0d,0d,0d]
  unit = dblarr(8,8) & unit[*,2] = 1d
  poly2d_check_image, errors, poly_2d(unit,p,q,2,1,1), [u^2 * (3d - 2d*u)], $
                      'Vertical DOUBLE cubic tail', tolerance=1d-32

  ; Fractional weights on both axes must preserve a constant integer image.
  p = [0.3d,0d,0d,0d] & q = [0.13d,0d,0d,0d]
  foreach level, [127ull,not 0ull] do begin
    image = replicate(level,3,2)
    for mode=1,2 do poly2d_check_image, errors, poly_2d(image,p,q,mode,1,1), [level], $
                      'Constant ULONG64 at fractional coordinates'
  endforeach

  p = [0.,0.,1.,0.] & q = [0.,1.,0.,0.]
  ; Bilinear interpolation on this ramp gives x + 3*y.
  center = 0.5d + 2d^(-30)
  poly2d_check_image, errors, poly_2d(dindgen(3,3),p,q,1,1,1,pixel_center=center), $
                      [4d*center], 'DOUBLE PIXEL_CENTER'

  ; Adjacent integer rows here have the same FLOAT representation.
  h = 2L^24 + 2
  image = bytarr(2,h) & image[0,h-1] = 127b
  cropped = poly_2d(image,p,q,0,1,h)
  poly2d_check_image, errors, cropped[0,h-1], 127b, 'Identity crop above 2^24'
  ; Also exercise the polynomial path without the identity shortcut.
  q = [double(h-1),0d,0d,0d]
  poly2d_check_image, errors, poly_2d(image,p,q,0,1,1), [127b], 'Nearest row above 2^24'
  poly2d_check_image, errors, poly_2d(image,p,q,0,1,1,missing=0), [127b], 'Nearest row above 2^24 with MISSING'
end

pro poly2d_check_resizing, errors
  compile_opt idl2
  p = [0.,0.,1.,0.] & q = [0.,1.,0.,0.]
  image = indgen(3,2)
  expected = fix([[0,1,2,2], [3,4,5,5], [3,4,5,5]])
  poly2d_check_image, errors, poly_2d(image,p,q,2,4,3,cubic=-0.5), expected, 'Extended identity edges'
  expected[3,*] = -1 & expected[*,2] = -1
  poly2d_check_image, errors, poly_2d(image,p,q,2,4,3,missing=-1), expected, 'Extended identity with MISSING'
end

pro poly2d_check_wide_strip, errors
  compile_opt idl2
  image = indgen(8,4)
  p = [0.125,0.,1./8192,0.] & q = [1.25,0.,0.,0.]
  ; The separable two-row output spans several blocks and ends in a partial block.
  one = poly_2d(image,p,q,2,40001,1,cubic=-0.5)
  two = poly_2d(image,p,q,2,40001,2,cubic=-0.5)
  poly2d_check_image, errors, two[*,0], one, 'First row of wide cubic strip'
  poly2d_check_image, errors, two[*,1], one, 'Second row of wide cubic strip'
end

pro test_poly2d_polynomial, no_exit=no_exit
  compile_opt idl2
  errors = 0L
  poly2d_check_edges, errors, 3
  poly2d_check_edges, errors, 1
  poly2d_check_precision, errors
  poly2d_check_resizing, errors
  poly2d_check_wide_strip, errors

  ; P maps to 1 + x^3 + x*y^2 and Q to 2 + y^3 + 2*x.
  image = indgen(13,12)
  p = fltarr(4,4) & q = p
  p[0,0] = 1 & p[0,3] = 1 & p[2,1] = 1
  q[0,0] = 2 & q[3,0] = 1 & q[0,1] = 2
  expected = fix([[27,54,87], [40,68,102]])
  for mode = 0, 2 do begin
    poly2d_check_image, errors, poly_2d(image,p,q,mode,3,2), expected, 'Mixed and cubic powers'
    poly2d_check_image, errors, poly_2d(image,reform(p,16),reform(q,16),mode,3,2,missing=-99), $
                        expected, 'Flattened polynomial coefficients'
  endfor

  ; At fixed y this map is linear in x. Its entire row of cubic taps fits.
  image = findgen(16,12)
  p = [2.,0.,0.25,0.25] & q = [2.,0.5,0.,0.]
  expected = fltarr(5,3)
  for y=0,2 do for x=0,4 do expected[x,y] = 2 + 0.25*x*(1+y) + 16*(2+0.5*y)
  poly2d_check_image, errors, poly_2d(image,p,q,1,5,3), expected, 'Bilinear on an interior row', tolerance=1e-5
  poly2d_check_image, errors, poly_2d(image,p,q,2,5,3,cubic=-0.5,missing=-99), expected, $
                      'Cubic on an interior row', tolerance=1e-5

  ; Exercise the general degree loop with powers beyond a 4x4 coefficient array.
  p = fltarr(5,5) & q = p & p[0,4] = 0.5 & q[3,1] = 0.5
  expected = [[0.,0.5,8.], [0.,8.5,24.]]
  poly2d_check_image, errors, poly_2d(image,p,q,1,3,2), expected, 'Degree-four map', tolerance=1e-6

  ; IDL impulse and PIXEL_CENTER results. A nonlinear map distinguishes
  ; shifting the evaluation point from adding an offset to the constant term.
  image = findgen(7,6)
  p = fltarr(4,4) & q = p
  p[0,0] = 1 & p[0,2] = 0.5 & q[1,1] = 0.5
  expected = [[2.,4.75,8.5], [3.75,10.,17.25]]
  poly2d_check_image, errors, poly_2d(image,p,q,1,3,2,pixel_center=0.5), expected, 'PIXEL_CENTER'

  image = fltarr(7,6) & image[2,2] = 1
  p = fltarr(4,4) & q = p & p[0,0] = 2.25 & q[0,0] = 2
  poly2d_check_image, errors, poly_2d(image,p,q,2,1,1), [0.84375], 'Default cubic kernel', tolerance=1e-6
  poly2d_check_image, errors, poly_2d(image,p,q,0,1,1,cubic=0), [1.], 'Zero CUBIC keyword'
  poly2d_check_image, errors, poly_2d(image,p,q,0,1,1,cubic=-0.5), [0.8671875], 'Cubic -0.5', tolerance=1e-6
  poly2d_check_image, errors, poly_2d(image,p,q,0,1,1,/cubic), [0.890625], 'Positive CUBIC', tolerance=1e-6

  p[0,0] = 2.12345 & p[0,1] = 0.25
  poly2d_check_image, errors, poly_2d(image,p,q,2,3,1,cubic=-0.5), [0.96472228,0.72946244,0.39176828], $
                      'Fractional cubic weights', tolerance=1e-6
  image = fltarr(7,6) & image[0,*] = 1
  p[0,0] = 0 & q[0,0] = 2.25
  poly2d_check_image, errors, poly_2d(image,p,q,2,5,1,cubic=-0.5), [1.,0.796875,0.5,0.203125,0.], $
                      'Cubic taps on the left edge', tolerance=1e-6
  poly2d_check_image, errors, poly_2d(image,p,q,2,5,1,/cubic), [1.,0.75,0.5,0.25,0.], $
                      'Positive CUBIC on the left edge', tolerance=1e-6
  image = reform(findgen(4),1,4)
  p = fltarr(4,4) & q = p & p[0,0] = 0.25 & q[0,0] = 0.25 & q[1,0] = 1
  expected = reform([0.1796875,1.25,2.2734375,3.0703125],1,4)
  poly2d_check_image, errors, poly_2d(image,p,q,2,1,4,cubic=-0.5,missing=-99), expected, $
                      'Cubic taps on a single-column image', tolerance=1e-6

  image = findgen(5,4)
  p = [0.,0.,1.,0.] & q = [0.,1.,0.,0.]
  poly2d_check_image, errors, poly_2d(image,[p,0],q,0,2,2), image[0:1,0:1], 'Trailing P coefficient'
  poly2d_check_image, errors, poly_2d(image,p,[q,0],0,2,2), image[0:1,0:1], 'Trailing Q coefficient'
  z = complex(image,100-image)
  expected = replicate(complex(-99,0),6,4) & expected[0:4,*] = z
  poly2d_check_image, errors, poly_2d(z,p,q,1,6,4,missing=-99), expected, 'Complex missing pixel'
  p[0] = 0.5
  poly2d_check_image, errors, poly_2d(z,p,q,1,3,2,/tpool_nothread), $
                      (z[0:2,0:1] + z[1:3,0:1])*0.5, 'Complex interpolation', tolerance=1e-6

  if errors gt 0 then begin
    message, strtrim(errors,2) + ' POLY_2D checks failed', /continue
    if ~keyword_set(no_exit) then exit, status=1
  endif
end
