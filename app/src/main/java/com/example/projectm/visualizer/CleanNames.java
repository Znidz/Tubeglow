package com.example.projectm.visualizer;

import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * Stars out swear words in a visual's name ("f***ing"), for the Google Play version. Only what the
 * screen shows changes: files, saved choices and the engine keep the real name.
 */
final class CleanNames {
    private static final Pattern WORDS = Pattern.compile(
            "fuck|shit|cunt|bitch|whore|slut|asshole|dickhead|dick(?=less)|dildo|bastard|orgasm|nipple|boob|cock(?=head|suck)"
            + "|(?<![a-z])(?:piss|wank|turd|dick(?![a-z])|cock(?![a-z])|sex(?=(?:y|es)?(?![a-z])))",
            Pattern.CASE_INSENSITIVE);

    private CleanNames() { }

    static String clean(String name) {
        Matcher found = WORDS.matcher(name);
        StringBuilder result = null;
        while (found.find()) {
            if (result == null) result = new StringBuilder(name);
            for (int i = found.start() + 1; i < found.end(); i++) result.setCharAt(i, '*');
        }
        return result == null ? name : result.toString();
    }
}
