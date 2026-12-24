; reserving data
skip	0x0
skip	0x0
; -------------- 0d26 address

; variables
.n	0d0	; user input
.accA	0d4
.fac	0d8
.comp	0d12
.cptr	0d16

; output fields variables
.accB	0d5
.accC	0d6
.accD	0d7


; initializing
write   cptr 0d12
write   accA 0d1
write   fac 0d1
; ------------ 0d65 address

; input
read    0d0
add     n 0xFFFFFFD0	; convert ascii code to digit
; ------------ 0d91 address

.loop	0d32

; -------------------------
; factorial loop
; -------------------------
write   loop 0d91
write   cptr fac
le      comp n		; 0x30 is ascii '0' code
mul     accA fac		; apply factoring
add     fac 0x1		; increment the factor
jnz     loop comp	; loop break condition check


; output
print   accA
print   accB
print   accC
print   accD

end
