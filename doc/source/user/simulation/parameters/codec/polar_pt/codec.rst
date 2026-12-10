.. _codec-polar_pt:

Codec Pre-transformed Polar
***************************

A pre-transformed polar code is a polar code in which some of the frozen bits
are *dynamic*: instead of being set to zero, a dynamic frozen bit is the sum
(modulo 2) of some information bits. The |PAC| codes and the polar codes
concatenated with parity checks are particular cases. The positions of the
frozen bits come from the frozen bits generator (see the
:ref:`enc-polar_pt-enc-fb-gen-method` parameter) and the dynamic frozen bits
are described in a file (see the :ref:`enc-polar_pt-enc-pt-path` parameter).

.. toctree::
   :maxdepth: 2
   :caption: Contents

   encoder.rst
   decoder.rst
