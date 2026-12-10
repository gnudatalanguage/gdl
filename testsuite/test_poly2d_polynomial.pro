pro poly2d_check_image, actual, expected, label, tolerance=tolerance
  if array_equal(size(actual), size(expected)) then begin
    if n_elements(tolerance) eq 0 then begin
      if array_equal(actual, expected) then return
    endif else if min(abs(actual - expected) le tolerance) then return
  endif
  message, label, /continue
  exit, status=1
end

pro poly2d_check_edges, degree
  compile_opt idl2
  image = findgen(5, 4)
  p = fltarr(degree+1, degree+1) & q = p
  p[0,1] = 1 & q[1,0] = 1
  poly2d_check_image, poly_2d(image, p, q), image, 'Identity'
  for mode = 0, 2 do begin
    poly2d_check_image, poly_2d(image,p,q,mode,missing=-99), image, 'Identity with MISSING'
    poly2d_check_image, poly_2d(image,p,q,mode,3,2), image[0:2,0:1], 'Cropped identity'
  endfor

  ; IDL 9.0 returns the whole nearest pixel when either coordinate is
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
    poly2d_check_image, poly_2d(image,p,q,mode,7,5), edge, 'Enlarged output at edges'
    poly2d_check_image, poly_2d(image,p,q,mode,7,5,missing=-99), filled, 'Missing pixels'
  endfor
end

pro poly2d_check_precision
  compile_opt idl2
  p = [2.15,0.,0.,0.] & q = [2.1,0.,0.,0.]
  foreach level, [1b,127b,255b] do begin
    image = replicate(level,8,8)
    poly2d_check_image, poly_2d(image,p,q,2,1,1,cubic=-0.5), [level], 'Constant BYTE cubic'
  endforeach
  level = not 0ull
  poly2d_check_image, poly_2d(replicate(level,8,8),p,q,2,1,1,cubic=-0.5), [level], 'Constant ULONG64 cubic'

  ; Truncating the coordinate after a fused multiply/add would select column 0.
  image = indgen(50,2) & p = [-2.9,0.,0.1,0.] & q = [0.,1.,0.,0.]
  one = poly_2d(image,p,q,0,40,1) & two = poly_2d(image,p,q,0,40,2)
  poly2d_check_image, one[39], 1s, 'Rounded nearest coordinate'
  poly2d_check_image, one, two[*,0], 'One-row and multi-row nearest coordinates'

  image = lonarr(8,8) & image[2,*] = 1000000000L
  p = [2.99995,0.,0.,0.] & q = [2.,0.,0.,0.]
  u = 3d - double(p[0])
  tail = 1d9 * u^2 * (3d - 2d*u)
  poly2d_check_image, poly_2d(image,p,q,2,1,1), [long(tail)], 'LONG default cubic near next pixel'
  poly2d_check_image, poly_2d(double(image),p,q,2,1,1), [tail], 'DOUBLE default cubic near next pixel', tolerance=2d-7
end

pro poly2d_check_resizing
  compile_opt idl2
  p = [0.,0.,1.,0.] & q = [0.,1.,0.,0.]
  image = indgen(3,2)
  expected = fix([[0,1,2,2], [3,4,5,5], [3,4,5,5]])
  poly2d_check_image, poly_2d(image,p,q,2,4,3,cubic=-0.5), expected, 'Extended identity edges'
  expected[3,*] = -1 & expected[*,2] = -1
  poly2d_check_image, poly_2d(image,p,q,2,4,3,missing=-1), expected, 'Extended identity with MISSING'

  ; Adjacent integer rows here have the same FLOAT representation.
  h = 2L^24 + 2
  image = bytarr(2,h) & image[0,h-1] = 127b
  cropped = poly_2d(image,p,q,0,1,h)
  poly2d_check_image, cropped[0,h-1], 127b, 'Identity crop above 2^24'
end

pro poly2d_check_wide_strip
  compile_opt idl2
  image = indgen(8,4)
  p = [0.125,0.,1./8192,0.] & q = [1.25,0.,0.,0.]
  ; The separable two-row output spans several blocks and ends in a partial block.
  one = poly_2d(image,p,q,2,40001,1,cubic=-0.5)
  two = poly_2d(image,p,q,2,40001,2,cubic=-0.5)
  poly2d_check_image, two[*,0], one, 'First row of wide cubic strip'
  poly2d_check_image, two[*,1], one, 'Second row of wide cubic strip'
end

pro test_poly2d_polynomial
  compile_opt idl2
  poly2d_check_edges, 3
  poly2d_check_edges, 1
  poly2d_check_precision
  poly2d_check_resizing
  poly2d_check_wide_strip

  ; P maps to 1 + x^3 + x*y^2 and Q to 2 + y^3 + 2*x.
  image = indgen(13,12)
  p = fltarr(4,4) & q = p
  p[0,0] = 1 & p[0,3] = 1 & p[2,1] = 1
  q[0,0] = 2 & q[3,0] = 1 & q[0,1] = 2
  expected = fix([[27,54,87], [40,68,102]])
  for mode = 0, 2 do begin
    poly2d_check_image, poly_2d(image,p,q,mode,3,2), expected, 'Mixed and cubic powers'
    poly2d_check_image, poly_2d(image,reform(p,16),reform(q,16),mode,3,2,missing=-99), $
                        expected, 'Flattened polynomial coefficients'
  endfor

  ; At fixed y this map is linear in x. Its entire row of cubic taps fits.
  image = findgen(16,12)
  p = [2.,0.,0.25,0.25] & q = [2.,0.5,0.,0.]
  expected = fltarr(5,3)
  for y=0,2 do for x=0,4 do expected[x,y] = 2 + 0.25*x*(1+y) + 16*(2+0.5*y)
  poly2d_check_image, poly_2d(image,p,q,1,5,3), expected, 'Bilinear on an interior row', tolerance=1e-5
  poly2d_check_image, poly_2d(image,p,q,2,5,3,cubic=-0.5,missing=-99), expected, $
                      'Cubic on an interior row', tolerance=1e-5

  ; Exercise the general degree loop with powers beyond a 4x4 coefficient array.
  p = fltarr(5,5) & q = p & p[0,4] = 0.5 & q[3,1] = 0.5
  expected = [[0.,0.5,8.], [0.,8.5,24.]]
  poly2d_check_image, poly_2d(image,p,q,1,3,2), expected, 'Degree-four map', tolerance=1e-6

  ; IDL 9.0 impulse and PIXEL_CENTER results. A nonlinear map distinguishes
  ; shifting the evaluation point from adding an offset to the constant term.
  image = findgen(7,6)
  p = fltarr(4,4) & q = p
  p[0,0] = 1 & p[0,2] = 0.5 & q[1,1] = 0.5
  expected = [[2.,4.75,8.5], [3.75,10.,17.25]]
  poly2d_check_image, poly_2d(image,p,q,1,3,2,pixel_center=0.5), expected, 'PIXEL_CENTER'

  image = fltarr(7,6) & image[2,2] = 1
  p = fltarr(4,4) & q = p & p[0,0] = 2.25 & q[0,0] = 2
  poly2d_check_image, poly_2d(image,p,q,2,1,1), [0.84375], 'Default cubic kernel', tolerance=1e-6
  poly2d_check_image, poly_2d(image,p,q,0,1,1,cubic=0), [1.], 'Zero CUBIC keyword'
  poly2d_check_image, poly_2d(image,p,q,0,1,1,cubic=-0.5), [0.8671875], 'Cubic -0.5', tolerance=1e-6
  poly2d_check_image, poly_2d(image,p,q,0,1,1,/cubic), [0.890625], 'Positive CUBIC', tolerance=1e-6

  p[0,0] = 2.12345 & p[0,1] = 0.25
  poly2d_check_image, poly_2d(image,p,q,2,3,1,cubic=-0.5), [0.96472228,0.72946244,0.39176828], $
                      'Fractional cubic weights', tolerance=1e-6
  image = fltarr(7,6) & image[0,*] = 1
  p[0,0] = 0 & q[0,0] = 2.25
  poly2d_check_image, poly_2d(image,p,q,2,5,1,cubic=-0.5), [1.,0.796875,0.5,0.203125,0.], $
                      'Cubic taps on the left edge', tolerance=1e-6
  poly2d_check_image, poly_2d(image,p,q,2,5,1,/cubic), [1.,0.75,0.5,0.25,0.], $
                      'Positive CUBIC on the left edge', tolerance=1e-6
  image = reform(findgen(4),1,4)
  p = fltarr(4,4) & q = p & p[0,0] = 0.25 & q[0,0] = 0.25 & q[1,0] = 1
  expected = reform([0.1796875,1.25,2.2734375,3.0703125],1,4)
  poly2d_check_image, poly_2d(image,p,q,2,1,4,cubic=-0.5,missing=-99), expected, $
                      'Cubic taps on a single-column image', tolerance=1e-6

  image = findgen(5,4)
  p = [0.,0.,1.,0.] & q = [0.,1.,0.,0.]
  poly2d_check_image, poly_2d(image,[p,0],q,0,2,2), image[0:1,0:1], 'Trailing P coefficient'
  poly2d_check_image, poly_2d(image,p,[q,0],0,2,2), image[0:1,0:1], 'Trailing Q coefficient'
  z = complex(image,100-image)
  expected = replicate(complex(-99,0),6,4) & expected[0:4,*] = z
  poly2d_check_image, poly_2d(z,p,q,1,6,4,missing=-99), expected, 'Complex missing pixel'
  p[0] = 0.5
  poly2d_check_image, poly_2d(z,p,q,1,3,2,/tpool_nothread), $
                      (z[0:2,0:1] + z[1:3,0:1])*0.5, 'Complex interpolation', tolerance=1e-6
  large = replicate(not 0ull, 3, 2)
  poly2d_check_image, poly_2d(large,p,q,1,2,2), large[0:1,*], 'ULONG64 bilinear limit'
end
