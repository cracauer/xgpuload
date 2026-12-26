xgpuload displays a periodically updating histogram of the GPU load, as
reported by nvidia-smi for NVIDIA GPUs or by the amdgpu driver of Linux or
FreeBSD for AMD GPUs.

To get the load in a different way, for example from another host, set the
environment variable XGPULOAD_NVIDIA_SMI or XGPULOAD_COMMAND.  See the manual
page for details.

xgpuload is derived from xload, the X.Org system load average display:

  https://gitlab.freedesktop.org/xorg/app/xload
