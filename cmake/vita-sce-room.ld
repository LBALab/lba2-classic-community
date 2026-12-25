/* vita-elf-create writes its SCE tables (module info, import stubs) into the
   gap after the code segment. The SDK's default script puts the data segment
   on the next 64 KiB boundary, so a build whose code ends just short of one
   leaves no room and vita-elf-create fails ("segment 1 overlaps"). Moving the
   location counter past .eh_frame keeps 8 KiB free before that boundary is
   chosen; the gap belongs to no section, so the file does not grow. */
SECTIONS
{
    . += 0x2000;
}
INSERT AFTER .eh_frame;
