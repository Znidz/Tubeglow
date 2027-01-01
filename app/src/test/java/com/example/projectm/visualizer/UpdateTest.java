package com.example.projectm.visualizer;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertNull;
import static org.junit.Assert.assertTrue;

import org.junit.Test;

public class UpdateTest {
    @Test public void tenIsNewerThanNine() {
        assertTrue(Update.compare("0.10", "0.9") > 0);
        assertTrue(Update.compare("0.2.0", "0.2.1") < 0);
        assertEquals(0, Update.compare("0.2", "0.2.0"));
    }

    @Test public void onlyAVersionTagCounts() {
        assertEquals("0.2.0", Update.versionIn("https://github.com/Znidz/Tubeglow/releases/tag/v0.2.0"));
        assertNull(Update.versionIn("https://github.com/Znidz/Tubeglow/releases"));
        assertNull(Update.versionIn("https://github.com/Znidz/Tubeglow/releases/tag/test-4"));
        assertNull(Update.versionIn(null));
    }
}
