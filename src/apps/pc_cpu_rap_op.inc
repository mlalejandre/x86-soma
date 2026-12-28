/* SOMA_1269_MAS_DEPRISA y SOMA_1278_VENTANAS: las instrucciones de pc_cpu_rap.inc, que lo incluye en el bucle y en la version de una sola (tras un prefijo) */
#define ALU(b, k) \
        case (b):     { REA; uint32_t v = (k) == 7 ? RL8 : RM8, g = R8(G); if ((k) == 7) { resta(c, v, g, 0, 1); break; } RE8(alu(c, k, v, g, 1)); break; } \
        case (b) + 1: { REA; uint32_t v = (k) == 7 ? RL : RM, g = RW(G); if ((k) == 7) { resta(c, v, g, 0, TAM); break; } RE(alu(c, k, v, g, TAM)); break; } \
        case (b) + 2: { REA; uint32_t v = RL8, r = alu(c, k, R8(G), v, 1); if ((k) != 7) R8(G) = (uint8_t)r; break; } \
        case (b) + 3: { REA; uint32_t v = RL, r = alu(c, k, RW(G), v, TAM); if ((k) != 7) RW(G) = (UW)r; break; } \
        case (b) + 4: { uint32_t r = P8(); r = alu(c, k, AL, r, 1); if ((k) != 7) AL = (uint8_t)r; break; } \
        case (b) + 5: { uint32_t r = PW(); r = alu(c, k, RW(PC_AX), r, TAM); if ((k) != 7) RW(PC_AX) = (UW)r; break; }
        ALU(0x00, 0) ALU(0x08, 1) ALU(0x10, 2) ALU(0x18, 3) ALU(0x20, 4) ALU(0x28, 5) ALU(0x30, 6) ALU(0x38, 7)
#undef ALU
        case 0x40 ... 0x47: RW(op) = (UW)incr(c, RW(op), TAM); break;
        case 0x48 ... 0x4F: RW(op) = (UW)decr(c, RW(op), TAM); break;
        case 0x50 ... 0x57: push(c, RW(op), TAM); break;
        case 0x58 ... 0x5F: { uint32_t v = pop(c, TAM); RW(op) = (UW)v; break; }
        case 0x68: push(c, PW(), TAM); break;
        case 0x6A: push(c, PS8(), TAM); break;
        /* los saltos, cada uno con lo suyo: la condicion se sabe sin otra tabla */
#define J(k) case 0x70 + (k): { uint32_t d = PS8(); if (cond(c, k)) IR(MIP((uint32_t)(p - c->fbias) + d)); break; }
        J(0) J(1) J(2) J(3) J(4) J(5) J(6) J(7) J(8) J(9) J(10) J(11) J(12) J(13) J(14) J(15)
#undef J
        case 0x80: { REA; uint32_t k = G, v = k == 7 ? RL8 : RM8, i = P8(); if (k == 7) { resta(c, v, i, 0, 1); break; } RE8(alu(c, k, v, i, 1)); break; }
        case 0x81: case 0x83: { REA; uint32_t k = G, i, v = k == 7 ? RL : RM; i = op == 0x81 ? PW() : PS8(); if (TAM == 2) i &= 0xFFFF; if (k == 7) { resta(c, v, i, 0, TAM); break; } if (!k) { RE(suma(c, v, i, 0, TAM)); break; } if (k == 5) { RE(resta(c, v, i, 0, TAM)); break; } RE(alu(c, k, v, i, TAM)); break; }
        case 0x84: { REA; logica(c, RL8 & R8(G), 1); break; }
        case 0x85: { REA; logica(c, RL & RW(G), TAM); break; }
        case 0x88: { REA; RE8(R8(G)); break; }
        case 0x89: { REA; RE(RW(G)); break; }
        case 0x8A: { REA; R8(G) = (uint8_t)RL8; break; }
        case 0x8B: { REA; RW(G) = (UW)RL; break; }
        case 0x8D: { REA; if (REG) ilegal(c); RW(G) = (UW)a; break; }
        case 0x90: break;
        case 0x91 ... 0x97: { uint32_t v = RW(op); RW(op) = RW(PC_AX); RW(PC_AX) = (UW)v; break; }
        case 0x98: if (TAM == 2) AX = (uint16_t)(int16_t)(int8_t)AL; else c->r[PC_AX].d = s_ext16(AX); break;
        case 0x99: RW(PC_DX) = (UW)((SW)RW(PC_AX) < 0 ? NADA : 0); break;
        case 0xA0: { uint32_t a = PA(); AL = (uint8_t)lee(c, SEGDS, a, 1); break; }
        case 0xA1: { uint32_t a = PA(); RW(PC_AX) = (UW)lee(c, SEGDS, a, TAM); break; }
        case 0xA2: { uint32_t a = PA(); esc(c, SEGDS, a, AL, 1); break; }
        case 0xA3: { uint32_t a = PA(); esc(c, SEGDS, a, RW(PC_AX), TAM); break; }
        case 0xA8: logica(c, AL & P8(), 1); break;
        case 0xA9: logica(c, RW(PC_AX) & PW(), TAM); break;
        case 0xB0 ... 0xB7: R8(op) = (uint8_t)P8(); break;
        case 0xB8 ... 0xBF: RW(op) = (UW)PW(); break;
        case 0xC1: case 0xD1: case 0xD3: { REA; uint32_t v = RM, k = op == 0xC1 ? P8() & 31 : op == 0xD1 ? 1 : CL & 31, w = TAM * 8, r;
            if (k && k < w && G == 4) { r = v << k; szp(c, r, TAM); uint32_t cf = v >> (w - k) & 1; c->aux = aux_de(cf, cf ^ (r >> (w - 1) & 1), 0); }
            else if (k && k < w && G == 5) { r = v >> k; szp(c, r, TAM); c->aux = aux_de(v >> (k - 1) & 1, ((r >> (w - 1)) ^ (r >> (w - 2))) & 1, 0); }
            else if (k && k < w && G == 7) { r = (uint32_t)((int32_t)(SW)v >> k); szp(c, r, TAM); c->aux = aux_de((uint32_t)((int32_t)(SW)v >> (k - 1)) & 1, 0, 0); }
            else r = gira(c, G, v, k, TAM);
            RE(r); break; }
        case 0xC2: { uint32_t n = P16(), e = pila(c, 0, TAM); IR(e); sp_pon(c, c->r[PC_SP].d + TAM + n); break; }
        case 0xC3: { uint32_t e = pila(c, 0, TAM); IR(e); sp_pon(c, c->r[PC_SP].d + TAM); break; }
        case 0xC6: { REA; if (G) ilegal(c); uint32_t v = P8(); RE8(v); break; }
        case 0xC7: { REA; if (G) ilegal(c); uint32_t v = PW(); RE(v); break; }
        case 0xC9: { uint32_t bp = c->r[PC_BP].d & SPM, v = lee(c, PC_SS, bp, TAM); sp_pon(c, bp + TAM); RW(PC_BP) = (UW)v; break; }
        case 0xE8: { uint32_t d = PW(), v = (uint32_t)(p - c->fbias), e = MIP(v + (TAM == 2 ? s_ext16(d) : d)); if (e > c->s[PC_CS].lim) falta(c, PCX_GP, 0); push(c, v, TAM); IR(e); break; }
        case 0xE9: { uint32_t d = PW(); IR(MIP((uint32_t)(p - c->fbias) + (TAM == 2 ? s_ext16(d) : d))); break; }
        case 0xEB: { uint32_t d = PS8(); IR(MIP((uint32_t)(p - c->fbias) + d)); break; }
        case 0x0F: {
            if (c->nivel < PCN_386) OTRA;
            uint32_t e1 = (uint32_t)(p - c->fbias), o2 = P8();
            switch (o2) {
#define J(k) case 0x80 + (k): { uint32_t d = TAM == 2 ? s_ext16(P16()) : P32(); if (cond(c, k)) IR(MIP((uint32_t)(p - c->fbias) + d)); break; }
            J(0) J(1) J(2) J(3) J(4) J(5) J(6) J(7) J(8) J(9) J(10) J(11) J(12) J(13) J(14) J(15)
#undef J
            case 0x90 ... 0x9F: { REA; RE8((uint32_t)cond(c, o2)); break; }
            case 0xAF: { REA; uint32_t v = RL; RW(G) = (UW)NG(imul)(c, RW(G), v); break; }
            case 0xB6: { REA; RW(G) = (UW)RL8; break; }
            case 0xB7: { REA; RW(G) = (UW)(REG ? R16(m) : lee(c, (int)sg, a, 2)); break; }
            case 0xBE: { REA; RW(G) = (UW)(int32_t)(int8_t)RL8; break; }
            case 0xBF: { REA; RW(G) = (UW)s_ext16(REG ? R16(m) : lee(c, (int)sg, a, 2)); break; }
            case 0xA0: case 0xA8: NG(mete_seg)(c, o2 == 0xA0 ? PC_FS : PC_GS); break;
            case 0xA1: case 0xA9: NG(saca_seg)(c, o2 == 0xA1 ? PC_FS : PC_GS); break;
            case 0xB4: case 0xB5: { REA; if (REG) ilegal(c); uint32_t v = lee(c, (int)sg, a, TAM), s = lee(c, (int)sg, MAS(TAM), 2); carga_seg(c, o2 == 0xB4 ? PC_FS : PC_GS, s); RW(G) = (UW)v; break; }
            default: IR(e1); OTRA;
            }
            break; }
        /* SOMA_1278_VENTANAS: lo que mas usan los programas de ventanas: segmentos, llamadas lejanas, punteros, cadenas sueltas */
        case 0x06: case 0x0E: case 0x16: case 0x1E: NG(mete_seg)(c, (int)(op >> 3)); break;
        case 0x07: case 0x1F: NG(saca_seg)(c, (int)(op >> 3)); break;
        case 0x69: { REA; uint32_t v = RL, i = PW(); RW(G) = (UW)NG(imul)(c, v, i); break; }
        case 0x6B: { REA; uint32_t v = RL, i = PS8(); RW(G) = (UW)NG(imul)(c, v, i); break; }
        case 0x86: { REA; uint32_t v = RM8, g = R8(G); RE8(g); R8(G) = (uint8_t)v; break; }
        case 0x87: { REA; uint32_t v = RM, g = RW(G); RE(g); RW(G) = (UW)v; break; }
        case 0x8C: { REA; uint32_t k = G; if (k > (c->nivel >= PCN_386 ? 5u : 3u)) ilegal(c); if (REG) RW(m) = (UW)c->s[k].sel; else esc(c, (int)sg, a, c->s[k].sel, 2); break; }
        case 0x8E: { REA; uint32_t k = G; if (k == PC_CS || k > (c->nivel >= PCN_386 ? 5u : 3u)) ilegal(c); uint32_t v = REG ? R16(m) : lee(c, (int)sg, a, 2); carga_seg(c, (int)k, v); if (k == PC_SS) c->sombra = 1; break; }
        case 0xC4: case 0xC5: { REA; if (REG) ilegal(c); uint32_t v = lee(c, (int)sg, a, TAM), s = lee(c, (int)sg, MAS(TAM), 2); carga_seg(c, op == 0xC4 ? PC_ES : PC_DS, s); RW(G) = (UW)v; break; }
        case 0xC8: { uint32_t n = P16(), nv = P8(); NG(enter)(c, n, nv); break; }
        case 0xC0: case 0xD0: case 0xD2: { REA; uint32_t v = RM8, k = op == 0xC0 ? P8() : op == 0xD0 ? 1 : CL, r = gira(c, G, v, k, 1); RE8(r); break; }
        case 0x9C: mira_v86(c); push(c, pcc_flags(c) & 0xFCFFFFu, TAM); break;
        case 0x9A: { uint32_t e = PW(), s = P16(); c->fp = p; llama_lejos(c, s, e, TAM); VUELTA; }
        case 0xCA: { uint32_t n = P16(); c->fp = p; ret_lejos(c, n, TAM); VUELTA; }
        case 0xCB: c->fp = p; ret_lejos(c, 0, TAM); VUELTA;
        case 0xCF: c->fp = p; iret(c, TAM); VUELTA;
        case 0xEA: { uint32_t e = PW(), s = P16(); c->fp = p; salta_lejos(c, s, e); VUELTA; }
        case 0xE0 ... 0xE2: { uint32_t d = PS8(), n = ADR == 4 ? c->r[PC_CX].d - 1 : (uint32_t)(uint16_t)(c->r[PC_CX].w - 1);
            if (n && (op == 0xE2 || ZF(c) == (op & 1))) IR(MIP((uint32_t)(p - c->fbias) + d));
            if (ADR == 4) c->r[PC_CX].d = n; else c->r[PC_CX].w = (uint16_t)n;
            break; }
        case 0xE3: { uint32_t d = PS8(); if (!(ADR == 4 ? c->r[PC_CX].d : c->r[PC_CX].w)) IR(MIP((uint32_t)(p - c->fbias) + d)); break; }
        case 0xEC: c->fp = p; AL = (uint8_t)puerto_l(c, DX, 1); VUELTA;
        case 0xEE: c->fp = p; puerto_e(c, DX, AL, 1); VUELTA;
        case 0xA4: case 0xA5: { int t = op & 1 ? TAM : 1; uint32_t si = IX(PC_SI), di = IX(PC_DI), v = lee(c, SEGDS, si, t); esc(c, PC_ES, di, v, t); IXP(PC_SI, si, t); IXP(PC_DI, di, t); break; }
        case 0xAA: case 0xAB: { int t = op & 1 ? TAM : 1; uint32_t di = IX(PC_DI); esc(c, PC_ES, di, c->r[PC_AX].d, t); IXP(PC_DI, di, t); break; }
        case 0xAC: { uint32_t si = IX(PC_SI); AL = (uint8_t)lee(c, SEGDS, si, 1); IXP(PC_SI, si, 1); break; }
        case 0xAD: { uint32_t si = IX(PC_SI); RW(PC_AX) = (UW)lee(c, SEGDS, si, TAM); IXP(PC_SI, si, TAM); break; }
        case 0xF6: { REA; switch (G) {
            case 0: case 1: { uint32_t v = RL8; logica(c, v & P8(), 1); break; }
            case 2: { uint32_t v = RM8; RE8(~v); break; }
            case 3: { uint32_t v = RM8, r = resta(c, 0, v, 0, 1); RE8(r); break; }
            case 4: op_mul8(c, RL8, 0); break;
            case 5: op_mul8(c, RL8, 1); break;
            case 6: op_div8(c, RL8, 0); break;
            default: op_div8(c, RL8, 1); break; } break; }
        case 0xF7: { REA; switch (G) {
            case 0: case 1: { uint32_t v = RL; logica(c, v & PW(), TAM); break; }
            case 2: { uint32_t v = RM; RE(~v); break; }
            case 3: { uint32_t v = RM, r = resta(c, 0, v, 0, TAM); RE(r); break; }
            case 4: NG(mul)(c, RL, 0); break;
            case 5: NG(mul)(c, RL, 1); break;
            case 6: NG(div)(c, RL, 0); break;
            default: NG(div)(c, RL, 1); break; } break; }
        case 0xF8: pon_cf(c, 0); break;
        case 0xF9: pon_cf(c, 1); break;
        case 0xFA: mira_iopl(c); c->fl &= ~(uint32_t)PF_I; break;
        case 0xFB: mira_iopl(c); if (!(c->fl & PF_I)) c->sombra = 1; c->fl |= PF_I; break;
        case 0xFC: c->fl &= ~(uint32_t)PF_D; break;
        case 0xFD: c->fl |= PF_D; break;
        case 0xFE: { REA; uint32_t k = G; if (k > 1) ilegal(c); uint32_t v = RM8, r = k ? decr(c, v, 1) : incr(c, v, 1); RE8(r); break; }
        case 0xFF: { REA; switch (G) {
            case 0: { uint32_t v = RM, r = incr(c, v, TAM); RE(r); break; }
            case 1: { uint32_t v = RM, r = decr(c, v, TAM); RE(r); break; }
            case 2: { uint32_t e = RL; if (e > c->s[PC_CS].lim) falta(c, PCX_GP, 0); push(c, (uint32_t)(p - c->fbias), TAM); IR(e); break; }
            case 4: { uint32_t e = RL; IR(e); break; }
            case 3: case 5: { if (REG) ilegal(c); uint32_t e = lee(c, (int)sg, a, TAM), s = lee(c, (int)sg, MAS(TAM), 2); c->fp = p; if (G == 3) llama_lejos(c, s, e, TAM); else salta_lejos(c, s, e); VUELTA; }
            case 6: { uint32_t v = RL; push(c, v, TAM); break; }
            default: ilegal(c); } break; }
