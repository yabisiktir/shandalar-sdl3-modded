package dev.shandalar;

import java.io.File;
import java.io.IOException;
import java.io.RandomAccessFile;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.channels.FileChannel;
import java.nio.charset.StandardCharsets;

/** Finds the functions at addresses in a native library, from the symbol table inside it. */
final class FunctionNames {
    private static final int SYMBOL_TABLE = 2;
    private static final int FUNCTION = 2;

    private FunctionNames() {
    }

    /** "name" for each address, or null where there is none. */
    static String[] find(File library, long[] addresses) {
        String[] names = new String[addresses.length];
        try (RandomAccessFile file = new RandomAccessFile(library, "r")) {
            ByteBuffer elf = file.getChannel().map(FileChannel.MapMode.READ_ONLY, 0, file.length());
            elf.order(ByteOrder.LITTLE_ENDIAN);
            if (elf.getInt(0) == 0x464c457f) {
                search(elf, elf.get(4) == 2, addresses, names);
            }
        } catch (IOException | IndexOutOfBoundsException | IllegalArgumentException e) {
            // Then the report has only addresses.
        }
        return names;
    }

    private static void search(ByteBuffer elf, boolean wide, long[] addresses, String[] names) {
        int sections = wide ? (int) elf.getLong(40) : elf.getInt(32);
        int sectionSize = elf.getShort(wide ? 58 : 46);
        int sectionCount = elf.getShort(wide ? 60 : 48);
        for (int i = 0; i < sectionCount; i++) {
            int section = sections + i * sectionSize;
            if (elf.getInt(section + 4) != SYMBOL_TABLE) {
                continue;
            }
            int table = wide ? (int) elf.getLong(section + 24) : elf.getInt(section + 16);
            int end = table + (wide ? (int) elf.getLong(section + 32) : elf.getInt(section + 20));
            int link = sections + elf.getInt(section + (wide ? 40 : 24)) * sectionSize;
            int strings = wide ? (int) elf.getLong(link + 24) : elf.getInt(link + 16);
            for (int symbol = table; symbol < end; symbol += wide ? 24 : 16) {
                if ((elf.get(symbol + (wide ? 4 : 12)) & 15) != FUNCTION) {
                    continue;
                }
                long start = (wide ? elf.getLong(symbol + 8) : elf.getInt(symbol + 4) & 0xffffffffL) & ~1L;
                long size = wide ? elf.getLong(symbol + 16) : elf.getInt(symbol + 8) & 0xffffffffL;
                for (int j = 0; j < addresses.length; j++) {
                    if (addresses[j] >= start && addresses[j] < start + size) {
                        names[j] = string(elf, strings + elf.getInt(symbol));
                    }
                }
            }
        }
    }

    private static String string(ByteBuffer elf, int start) {
        int end = start;
        while (elf.get(end) != 0 && end - start < 200) {
            end++;
        }
        byte[] bytes = new byte[end - start];
        for (int i = 0; i < bytes.length; i++) {
            bytes[i] = elf.get(start + i);
        }
        return new String(bytes, StandardCharsets.UTF_8);
    }
}
