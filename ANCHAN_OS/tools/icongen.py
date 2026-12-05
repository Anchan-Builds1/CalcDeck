#!/usr/bin/env python3
"""Regenerates include/icons.h from the ASCII-art icons below.
Edit the '#' / '.' art (16 rows x 16 columns each), run:  python3 tools/icongen.py
"""
import math
def blank(): return [[0]*16 for _ in range(16)]
def art(rows):
    assert len(rows)==16, len(rows)
    g=blank()
    for y,r in enumerate(rows):
        assert len(r)==16,(y,len(r),r)
        for x,c in enumerate(r): g[y][x]=1 if c=='#' else 0
    return g
def ring(g,cx,cy,r0,r1):
    for y in range(16):
        for x in range(16):
            d=math.hypot(x-cx,y-cy)
            if r0<=d<=r1: g[y][x]=1
def line(g,x0,y0,x1,y1):
    dx,dy=abs(x1-x0),abs(y1-y0); sx=1 if x0<x1 else -1; sy=1 if y0<y1 else -1; e=dx-dy
    while True:
        g[y0][x0]=1
        if (x0,y0)==(x1,y1): break
        e2=2*e
        if e2>-dy: e-=dy; x0+=sx
        if e2<dx: e+=dx; y0+=sy

calc=art([
"................",
"..############..",
"..#..........#..",
"..#.########.#..",
"..#.########.#..",
"..#..........#..",
"..#.##.##.##.#..",
"..#.##.##.##.#..",
"..#..........#..",
"..#.##.##.##.#..",
"..#.##.##.##.#..",
"..#..........#..",
"..#.##.##.##.#..",
"..#.##.##.##.#..",
"..############..",
"................"])

clock=blank(); ring(clock,7.5,7.5,6.0,7.6)
line(clock,7,7,7,3); line(clock,8,8,11,8); line(clock,7,7,8,7); line(clock,8,7,8,8)

sw=blank(); ring(sw,7.5,9.0,5.6,7.1)
for x in (6,7,8,9): sw[0][x]=1
sw[1][7]=sw[1][8]=1; sw[2][7]=sw[2][8]=1
for x in (12,13): sw[3][x]=1
sw[4][13]=1; sw[4][12]=1
line(sw,7,9,10,6); sw[9][8]=1; sw[9][7]=1; sw[8][7]=1; sw[8][8]=1

timer=art([
"................",
"..############..",
"...#........#...",
"...#.######.#...",
"....#.####.#....",
"....#..##..#....",
".....#....#.....",
"......#..#......",
"......#..#......",
".....#....#.....",
"....#..##..#....",
"....#.####.#....",
"...#.######.#...",
"...##########...",
"..############..",
"................"])

notes=art([
"................",
"...########.....",
"...#......##....",
"...#......#.#...",
"...#......####..",
"...#.........#..",
"...#.######..#..",
"...#.........#..",
"...#.######..#..",
"...#.........#..",
"...#.####....#..",
"...#.........#..",
"...#.........#..",
"...###########..",
"................",
"................"])

gear=art([
"................",
".......##.......",
"..##...##...##..",
"..###.####.###..",
"...##########...",
"....###..###....",
".#####....#####.",
"..###......###..",
"..###......###..",
".#####....#####.",
"....###..###....",
"...##########...",
"..###.####.###..",
"..##...##...##..",
".......##.......",
"................"])

blocks=blank()
def cellpx(cx,cy):
    for dy in range(3):
        for dx in range(3): blocks[cy*4+dy][cx*4+dx]=1
for c in [(3,0),(3,1),(1,1),(0,2),(1,2),(2,2),(0,3),(1,3),(2,3),(3,3)]: cellpx(*c)

icons={'ICON_CALC':calc,'ICON_CLOCK':clock,'ICON_STOPWATCH':sw,'ICON_TIMER':timer,'ICON_NOTES':notes,'ICON_BLOCKS':blocks,'ICON_SETTINGS':gear}
for n,g in icons.items():
    print(n)
    for r in g: print(''.join('#' if v else '.' for v in r))
out=["#pragma once","#include <Arduino.h>","","// 16x16 monochrome pixel-art icons (1 bit/pixel, MSB first, 2 bytes per row).","// Generated from ASCII art - see README for how to edit.",""]
for n,g in icons.items():
    out.append(f"static const uint8_t {n}[32] PROGMEM = {{")
    for y in range(16):
        b0=sum(g[y][x]<<(7-x) for x in range(8)); b1=sum(g[y][8+x]<<(7-x) for x in range(8))
        out.append(f"  0x{b0:02X}, 0x{b1:02X},"+("" if y<15 else ""))
    out.append("};"); out.append("")
import os
open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','include','icons.h'),'w').write("\n".join(out))
