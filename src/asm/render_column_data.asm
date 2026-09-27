.assume ADL=1
.section .text

.global _render_column_data
.type _render_column_data @function

_render_column_data:
    push ix
    ld ix,0
    add ix,sp

    

    pop ix
    ret
