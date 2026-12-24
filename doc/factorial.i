
skip0x0
skip0x0



.n0d0
.accA0d4
.fac0d8
.comp0d12
.cptr0d16


.accB0d5
.accC0d6
.accD0d7



write   cptr 0d12
write   accA 0d1
write   fac 0d1



read    0d0
add     n 0xFFFFFFD0


.loop0d32




write   loop 0d91
write   cptr fac
le      comp n
mul     accA fac
add     fac 0x1
jnz     loop comp



print   accA
print   accB
print   accC
print   accD

end
