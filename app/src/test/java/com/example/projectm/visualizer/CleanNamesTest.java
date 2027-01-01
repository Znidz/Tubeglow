package com.example.projectm.visualizer;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertSame;

import org.junit.Test;

public class CleanNamesTest {
    @Test public void starsOutSwearWords() {
        assertEquals("f***ing S*** mindf***", CleanNames.clean("fucking Shit mindfuck"));
        assertEquals("p***ed off - d***less b******", CleanNames.clean("pissed off - dickless bastard"));
    }

    @Test public void leavesOtherNamesAlone() {
        for (String name : new String[] {"Geiss - Drapes", "peacock", "Essex schwank", "orthoganal", "modicum", ""})
            assertSame(name, CleanNames.clean(name));
    }
}
