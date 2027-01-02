/**
 * @file
 * Pass files through external commands (filters)
 *
 * @authors
 * Copyright (C) 2017-2020 Richard Russon <rich@flatcap.org>
 * Copyright (C) 2023 Dennis Schön <mail@dennis-schoen.de>
 *
 * @copyright
 * This program is free software: you can redistribute it and/or modify it under
 * the terms of the GNU General Public License as published by the Free Software
 * Foundation, either version 2 of the License, or (at your option) any later
 * version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 * FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
 * details.
 *
 * You should have received a copy of the GNU General Public License along with
 * this program.  If not, see <http://www.gnu.org/licenses/>.
 */

/**
 * @page mutt_filter Pass files through external commands (filters)
 *
 * Pass files through external commands (filters)
 */

#include "config.h"
#include <stdbool.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>
#include "filter.h"
#include "signal2.h"

/**
 * filter_create_fd - Run a command on a pipe (optionally connect stdin/stdout)
 * @param[in]  cmd     Command line to invoke using `sh -c`
 * @param[out] fp_in   File stream pointing to stdin for the command process, can be NULL
 * @param[out] fp_out  File stream pointing to stdout for the command process, can be NULL
 * @param[out] fp_err  File stream pointing to stderr for the command process, can be NULL
 * @param[in]  fdin    If `fp_in` is NULL and fdin is not -1 then fdin will be used as stdin for the command process
 * @param[in]  fdout   If `fp_out` is NULL and fdout is not -1 then fdout will be used as stdout for the command process
 * @param[in]  fderr   If `fp_err` is NULL and fderr is not -1 then fderr will be used as stderr for the command process
 * @param[in]  envlist Environment variables
 * @retval num PID of the created process
 * @retval -1  Error creating pipes or forking
 *
 * This function provides multiple mechanisms to handle IO sharing for the
 * command process. File streams are prioritized over file descriptors if
 * present.
 *
 * @code{.c}
 *    filter_create_fd(commandline, NULL, NULL, NULL, -1, -1, -1);
 * @endcode
 *
 * Additionally, fp_in, fp_out, and fp_err will point to FILE* streams
 * representing the processes stdin, stdout, and stderr.
 */
pid_t filter_create_fd(const char *cmd, FILE **fp_in, FILE **fp_out, FILE **fp_err,
                       int fdin, int fdout, int fderr, char **envlist)
{
  int pin[2] = { 0 };
  int pout[2] = { 0 };
  int perr[2] = { 0 };
  int pid;

  /* Create pipes for each requested I/O stream (stdin, stdout, stderr).
   * On failure, clean up any already-created pipes before returning. */
  if (fp_in)
  {
    *fp_in = NULL;
    if (pipe(pin) == -1)
      return -1;
  }

  if (fp_out)
  {
    *fp_out = NULL;
    if (pipe(pout) == -1)
    {
      if (fp_in)
      {
        close(pin[0]);
        close(pin[1]);
      }
      return -1;
    }
  }

  if (fp_err)
  {
    *fp_err = NULL;
    if (pipe(perr) == -1)
    {
      if (fp_in)
      {
        close(pin[0]);
        close(pin[1]);
      }
      if (fp_out)
      {
        close(pout[0]);
        close(pout[1]);
      }
      return -1;
    }
  }

  /* Block signals around fork to prevent child from inheriting pending signals */
  mutt_sig_block_system();

  pid = fork();
  if (pid == 0)
  {
    /* Child process: redirect pipe ends to stdin/stdout/stderr via dup2(),
     * or use the caller-supplied file descriptors as fallback */
    mutt_sig_unblock_system(false);
    mutt_sig_reset_child_signals();

    if (fp_in)
    {
      close(pin[1]);
      dup2(pin[0], 0);
      close(pin[0]);
    }
    else if (fdin != -1)
    {
      dup2(fdin, 0);
      close(fdin);
    }

    if (fp_out)
    {
      close(pout[0]);
      dup2(pout[1], 1);
      close(pout[1]);
    }
    else if (fdout != -1)
    {
      dup2(fdout, 1);
      close(fdout);
    }

    if (fp_err)
    {
      close(perr[0]);
      dup2(perr[1], 2);
      close(perr[1]);
    }
    else if (fderr != -1)
    {
      dup2(fderr, 2);
      close(fderr);
    }

    execle(EXEC_SHELL, "sh", "-c", cmd, NULL, envlist);
    _exit(127);
  }
  else if (pid == -1)
  {
    /* Fork failed: clean up all pipe file descriptors */
    mutt_sig_unblock_system(true);

    if (fp_in)
    {
      close(pin[0]);
      close(pin[1]);
    }

    if (fp_out)
    {
      close(pout[0]);
      close(pout[1]);
    }

    if (fp_err)
    {
      close(perr[0]);
      close(perr[1]);
    }

    return -1;
  }

  /* Parent process: close the child's end of each pipe and wrap
   * the parent's end in a FILE stream for the caller */
  if (fp_out)
  {
    close(pout[1]);
    *fp_out = fdopen(pout[0], "r");
  }

  if (fp_in)
  {
    close(pin[0]);
    *fp_in = fdopen(pin[1], "w");
  }

  if (fp_err)
  {
    close(perr[1]);
    *fp_err = fdopen(perr[0], "r");
  }

  return pid;
}

/**
 * filter_create - Set up filter program
 * @param[in]  cmd     Command string
 * @param[out] fp_in   FILE pointer of stdin
 * @param[out] fp_out  FILE pointer of stdout
 * @param[out] fp_err  FILE pointer of stderr
 * @param[in]  envlist Environment variables
 * @retval num PID of filter
 */
pid_t filter_create(const char *cmd, FILE **fp_in, FILE **fp_out, FILE **fp_err, char **envlist)
{
  return filter_create_fd(cmd, fp_in, fp_out, fp_err, -1, -1, -1, envlist);
}

/**
 * filter_wait - Wait for the exit of a process and return its status
 * @param pid Process id of the process to wait for
 * @retval num Exit status of the process identified by pid
 * @retval -1  Error
 */
int filter_wait(pid_t pid)
{
  if (pid <= 0)
    return -1;

  int status = 0;
  const pid_t wait_ret = MUTT_RETRY_EINTR(waitpid(pid, &status, 0));

  mutt_sig_unblock_system(true);

  if (wait_ret == -1)
    return -1;

  return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}
