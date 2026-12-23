/* Unit tests for utilities
 * Copyright (C) 2010 Red Hat, Inc.
 *
 * SPDX-License-Identifier: LicenseRef-old-glib-tests
 *
 * This work is provided "as is"; redistribution and modification
 * in whole or in part, in any medium, physical or electronic is
 * permitted without restriction.
 *
 * This work is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *
 * In no event shall the authors or contributors be liable for any
 * direct, indirect, incidental, special, exemplary, or consequential
 * damages (including, but not limited to, procurement of substitute
 * goods or services; loss of use, data, or profits; or business
 * interruption) however caused and on any theory of liability, whether
 * in contract, strict liability, or tort (including negligence or
 * otherwise) arising in any way out of the use of this software, even
 * if advised of the possibility of such damage.
 *
 * Author: Matthias Clasen
 */

#include "glib.h"
#include "glib/gstdio.h"
#include "glib-private.h"

#ifdef G_OS_UNIX
#include <glob.h>
#include <paths.h>
#endif

static void
test_xdg_dirs (void)
{
#ifdef G_OS_UNIX
  char *xdg = NULL;
  const char *dir;
  const char * const *dirs;
  char *s = NULL;

  xdg = g_strdup (g_getenv ("XDG_CONFIG_HOME"));
  if (!xdg)
    xdg = g_build_filename (g_get_home_dir (), ".config", NULL);

  dir = g_get_user_config_dir ();

  g_assert_cmpstr (dir, ==, xdg);
  g_free (xdg);

  xdg = g_strdup (g_getenv ("XDG_DATA_HOME"));
  if (!xdg)
    xdg = g_build_filename (g_get_home_dir (), ".local", "share", NULL);

  dir = g_get_user_data_dir ();

  g_assert_cmpstr (dir, ==, xdg);
  g_free (xdg);

  xdg = g_strdup (g_getenv ("XDG_CACHE_HOME"));
  if (!xdg)
    xdg = g_build_filename (g_get_home_dir (), ".cache", NULL);

  dir = g_get_user_cache_dir ();

  g_assert_cmpstr (dir, ==, xdg);
  g_free (xdg);

  xdg = g_strdup (g_getenv ("XDG_STATE_HOME"));
  if (!xdg)
    xdg = g_build_filename (g_get_home_dir (), ".local/state", NULL);

  dir = g_get_user_state_dir ();

  g_assert_cmpstr (dir, ==, xdg);
  g_free (xdg);

  xdg = g_strdup (g_getenv ("XDG_RUNTIME_DIR"));
  if (!xdg)
    xdg = g_strdup (g_get_user_cache_dir ());

  dir = g_get_user_runtime_dir ();

  g_assert_cmpstr (dir, ==, xdg);
  g_free (xdg);

  xdg = (gchar *)g_getenv ("XDG_CONFIG_DIRS");
  if (!xdg)
    xdg = "/etc/xdg";

  dirs = g_get_system_config_dirs ();

  s = g_strjoinv (":", (gchar **)dirs);

  g_assert_cmpstr (s, ==, xdg);

  g_free (s);
#else
  g_test_skip ("User special dirs are not defined using environment variables on non-Unix systems");
#endif
}

#ifdef GLOB_PATHS
/* A search list's element can have `*` for a component: every package's bin
 * or share.  PREFIX has the packages a and b; only b has the program. */
static void
test_search_path_wildcard (void)
{
  gchar *prefix, *a_bin, *b_bin, *program, *path, *path_env;
  gchar *argv[] = { "wildcard-program", NULL };
  gchar *envp[] = { NULL, NULL };
  gchar *found, *out = NULL;
  GError *error = NULL;

  if (g_test_subprocess ())
    {
      const gchar * const *lists[] = { g_get_system_data_dirs (), g_get_system_config_dirs () };

      for (gsize i = 0; i < G_N_ELEMENTS (lists); i++)
        {
          g_assert_cmpuint (g_strv_length ((gchar **) lists[i]), ==, 3);
          g_assert_cmpstr (lists[i][0], ==, "/nonexistent");
          g_assert_true (g_str_has_suffix (lists[i][1], "/a/bin"));
          g_assert_true (g_str_has_suffix (lists[i][2], "/b/bin"));
        }
      return;
    }

  prefix = g_dir_make_tmp ("glib-wildcard-XXXXXX", &error);
  g_assert_no_error (error);
  a_bin = g_build_filename (prefix, "a", "bin", NULL);
  b_bin = g_build_filename (prefix, "b", "bin", NULL);
  program = g_build_filename (b_bin, "wildcard-program", NULL);
  path = g_strconcat ("/nonexistent:", prefix, "/*/bin", NULL);
  envp[0] = path_env = g_strconcat ("PATH=", path, NULL);

  g_assert_no_errno (g_mkdir_with_parents (a_bin, 0755));
  g_assert_no_errno (g_mkdir_with_parents (b_bin, 0755));
  g_file_set_contents (program, "#!" _PATH_BSHELL "\necho wildcard\n", -1, &error);
  g_assert_no_error (error);
  g_assert_no_errno (g_chmod (program, 0755));

  found = GLIB_PRIVATE_CALL (g_find_program_for_path) ("wildcard-program", path, NULL);
  g_assert_cmpstr (found, ==, program);
  g_free (found);
  g_assert_null (GLIB_PRIVATE_CALL (g_find_program_for_path) ("no-such-program", path, NULL));

  g_spawn_sync (NULL, argv, envp, G_SPAWN_SEARCH_PATH_FROM_ENVP, NULL, NULL,
                &out, NULL, NULL, &error);
  g_assert_no_error (error);
  g_assert_cmpstr (out, ==, "wildcard\n");
  g_free (out);

  g_setenv ("XDG_DATA_DIRS", path, TRUE);
  g_setenv ("XDG_CONFIG_DIRS", path, TRUE);
  g_test_trap_subprocess (NULL, 0, G_TEST_SUBPROCESS_DEFAULT);
  g_test_trap_assert_passed ();
  g_unsetenv ("XDG_DATA_DIRS");
  g_unsetenv ("XDG_CONFIG_DIRS");

  g_remove (program);
  g_rmdir (a_bin);
  g_rmdir (b_bin);
  for (const gchar *p = "ab"; *p != '\0'; p++)
    {
      gchar *dir = g_strdup_printf ("%s/%c", prefix, *p);
      g_rmdir (dir);
      g_free (dir);
    }
  g_rmdir (prefix);

  g_free (prefix);
  g_free (a_bin);
  g_free (b_bin);
  g_free (program);
  g_free (path);
  g_free (path_env);
}
#endif

int
main (int   argc,
      char *argv[])
{
  /* Note: We do *not* use G_TEST_OPTION_ISOLATE_DIRS here, as we want to test
   * the calculation of the XDG dirs from a real environment. */
  g_test_init (&argc, &argv, NULL);

  /* You almost certainly want to add a test to glib/tests/utils.c instead of here. */
  g_test_add_func ("/utils/xdgdirs", test_xdg_dirs);

#ifdef GLOB_PATHS
  g_test_add_func ("/utils-unisolated/search-path-wildcard", test_search_path_wildcard);
#endif

  return g_test_run ();
}
