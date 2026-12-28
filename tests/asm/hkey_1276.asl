// SOMA_1276_TECLAS_F: el dispositivo HKEY de un ThinkPad, de mentira, para probar el bloqueo Fn en QEMU. iasl hkey_1276.asl
// Cada cambio sale por el puerto E9h (la consola de depuracion de QEMU): F, F1-F12 delante; M, multimedia
DefinitionBlock ("", "SSDT", 2, "SOMA", "HKEY1276", 1)
{
    External (\_SB, DeviceObj)
    Scope (\_SB)
    {
        Device (HKEY)
        {
            Name (_HID, EisaId ("LEN0268"))
            Name (FL, Zero)
            OperationRegion (DBG, SystemIO, 0xE9, 1)
            Field (DBG, ByteAcc, NoLock, Preserve) { DB, 8 }
            Method (_STA, 0) { Return (0x0F) }
            Method (MHKV, 0) { Return (0x0100) }
            Method (MHKA, 0) { Return (0xFFFF) }
            Method (MHKC, 1) { }
            Method (MHKP, 0) { Return (Zero) }
#ifdef CON_BLOQUEO
            Method (GMKS, 0, Serialized) { Return (FL | 0x0602) }
            Method (SMKS, 1, Serialized) { FL = Arg0 & One  If (FL) { DB = 0x46 } Else { DB = 0x4D } }
#endif
        }
    }
}
