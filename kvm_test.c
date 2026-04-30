// Header file for input output functions
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/kvm.h>

#define RAM_SIZE 0x10000  // 64 KB

#define ENABLE_PAUSE false


// A simple VMM (virtual-machine-monitor) that implements the loop:
//   “Run guest → trap → emulate → resume”
// Where KVM is used as the hypervisor backend!

void my_pause(const char *reason) {
    if (ENABLE_PAUSE) {
        printf("Pause: %s\n", reason);
        printf("Press Enter to continue...");
        fflush(stdout); // Ensures the prompt appears immediately
        getchar();      // Waits for the user to press Enter
      }
}


int main(){
  printf("Running kvm_test\n");

  int kvm_fd = open("/dev/kvm", O_RDWR);
  int version = ioctl(kvm_fd, KVM_GET_API_VERSION, 0);
  printf("KVM version is: %d\n", version); // should be 12, for now only this API exists 
  int nr_vcpu =  ioctl(kvm_fd, KVM_CHECK_EXTENSION, KVM_CAP_NR_VCPUS);
  if (nr_vcpu < 0) {
    perror("KVM_CAP_NR_VCPUS");
    return 1;
  }  
  printf("Recommended maximum vCPUs that can be added: %d\n", nr_vcpu); // should be 12, for now only this API exists 

  int max_vcpu_id =  ioctl(kvm_fd, KVM_CHECK_EXTENSION, KVM_CAP_MAX_VCPU_ID);
  if (max_vcpu_id < 0) {
    perror("KVM_CAP_MAX_VCPU_ID");
    return 1;
  }  
  printf("Maximum assignable vCPUs on this machine: %d\n", max_vcpu_id);



  // Create VM
  // vm_fd is used to control the new VM. 
  // "The new VM has no virtual cpus and no memory."
  int vm_fd = ioctl(kvm_fd, KVM_CREATE_VM, 0);
  if (vm_fd < 0) {
    perror("KVM_CREATE_VM");
    return 1;
  }

  // Allocate guest memory for our new VM
  // Lets inspect if this creates a map region in /proc/<pid>/maps
  printf("My Process ID (PID) is: %d\n", getpid());
  my_pause("Check before mmap() call");
  // The guests memory is a anaonymous private mmap region!
  // A perfect example where the linux kernel plays the hypervisor employing
  // regular linux process memory management techniques to handle the guests memory
  // because the "virtual memory"-space is just a mmap region in the hypervisor!
  void *guest_mem = mmap(NULL, RAM_SIZE,
                         PROT_READ | PROT_WRITE, // <- rw-p column!
                         MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE,
                         -1, // not backed by a file => annonymous! 
                         0);
  if (guest_mem == MAP_FAILED) {
      perror("mmap");
      return 1;
  }
  my_pause("Check after mmap() call");

  
  // Tell KVM about the memory
  struct kvm_userspace_memory_region region = {
    // slots are NOT a represetation of memory stick slots in hardwhere
    // there use is a special KVM features, where you can treat regions of 
    // guest physical memory differntly. For example you can log access to specific
    // slots! Or make them read-only!
    .slot = 0,
    // offset in guest where userspace_addr memory is written
    .guest_phys_addr = 0,
    // how many bytes from userspace_addr are read
    .memory_size = RAM_SIZE,
    // memory from here is read
    .userspace_addr = (uintptr_t)guest_mem,
  };
  // "This ioctl allows the user to create, modify or delete a guest physical
  // memory slot." Thus the mmap region is provided to the VM as its physical memory
  if (ioctl(vm_fd, KVM_SET_USER_MEMORY_REGION, &region) < 0) {
    perror("KVM_SET_USER_MEMORY_REGION");
    return 1;
  }

  // Add vCPU to our VM
  // specifically we're the vCPU with id=0 to our VM (total 4096, recommeneded see KVM_CAP_NR_VCPUS)
  int vcpu_fd = ioctl(vm_fd, KVM_CREATE_VCPU, 0);
  if (vcpu_fd < 0) {
    perror("KVM_CREATE_VCPU");
    return 1;
  }

// TODO "To make our VM actually run something we need to load VM image and configure CPU registers properly.""

  // Load separetly compiled binary into the memory
  int bin_fd = open("guest-bin/guest", O_RDONLY);
  if (bin_fd < 0) {
	fprintf(stderr, "can not open binary file. Error code: %d\n", bin_fd);
	return 1;
  }
  // char *p = (char *)ram_start; // replaced with loading to guest mmap-region...
  char *p = (char *)guest_mem; // replaced with loading to guest mmap-region...

  for (;;) {
	int r = read(bin_fd, p, 4096);
	if (r <= 0) {
		break;
	}
	p += r;
  }
  close(bin_fd);

  // special registers
  struct kvm_sregs sregs;
  ioctl(vcpu_fd, KVM_GET_SREGS, &sregs);
  // Initialize selector and base with zeros
  sregs.cs.selector = sregs.cs.base = sregs.ss.selector = sregs.ss.base = sregs.ds.selector = sregs.ds.base = sregs.es.selector = sregs.es.base = sregs.fs.selector = sregs.fs.base = sregs.gs.selector = 0;
  // Save special registers
  ioctl(vcpu_fd, KVM_SET_SREGS, &sregs);

  // Initialize and save normal registers
  struct kvm_regs regs;
  regs.rflags = 0; // bit 1 must always be set to 1 in EFLAGS and RFLAGS
  regs.rip = 100; // our code runs from address 0
  ioctl(vcpu_fd, KVM_SET_REGS, &regs);

  // Code is loaded, registers are ready. Now we can start run the VM

  // "To run the VM we need to get a pointer to the “run state” for each VCPU and then enter a loop where the VM is run until it’s interrupted by I/O or other operations, where it passes the control back to the host."
  // => wow vm_exit will enter in this loop basically. This c-binary will be the userspace hypervisor right?"


  int runsz = ioctl(kvm_fd, KVM_GET_VCPU_MMAP_SIZE, 0);
  struct kvm_run *run = (struct kvm_run *) mmap(NULL, runsz, PROT_READ | PROT_WRITE, MAP_SHARED, vcpu_fd, 0);

  for (;;) {
	ioctl(vcpu_fd, KVM_RUN, 0); // ah we're starting AND continuing it here?
    printf("Exit reason: %d \n", run->exit_reason);
	switch (run->exit_reason) {
	case KVM_EXIT_IO:
      printf("IO port: %x, data: %x\n", run->io.port, *(int *)((char *)(run) + run->io.data_offset));
      break;
	case KVM_EXIT_SHUTDOWN:
      close(vcpu_fd);
      close(vm_fd);
      close(kvm_fd);
      return 0;
	}
  }
  // unreachable
  return 0;
}
