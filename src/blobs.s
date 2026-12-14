! blobs.s - binary data linked into the program (paths relative to the
! repository root: assemble with -I . from there, see Makefile.dc)

	.section .rodata

	.balign	32
	.globl	_tex_menu_font
_tex_menu_font:
	.incbin	"data/menu_font.tex"

	.balign	32
	.globl	_tex_font
_tex_font:
	.incbin	"data/font.tex"

	.balign	32
	.globl	_dxm_driver
_dxm_driver:
	.incbin	"dxm/player.bin"
	.balign	4
	.globl	_dxm_driver_end
_dxm_driver_end:

	.balign	32
	.globl	_dxm_module
_dxm_module:
	.incbin	"assets/happy.dxm"
	.balign	4
	.globl	_dxm_module_end
_dxm_module_end:
