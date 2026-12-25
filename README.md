xgpuload displays a periodically updating histogram of the GPU load, as
reported by nvidia-smi.

To run a different command instead of the local nvidia-smi, for example to
display the GPU load of another host, set the environment variable
XGPULOAD_NVIDIA_SMI.  See the manual page for details.

xgpuload is derived from xload, the X.Org system load average display:

  https://gitlab.freedesktop.org/xorg/app/xload
