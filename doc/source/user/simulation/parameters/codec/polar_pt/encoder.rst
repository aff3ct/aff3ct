.. _enc-polar_pt-encoder-parameters:

Pre-transformed Polar Encoder parameters
----------------------------------------

.. _enc-polar_pt-enc-type:

``--enc-type``
""""""""""""""

   :Type: text
   :Allowed values: ``POLAR_PT`` ``AZCW`` ``COSET`` ``USER``
   :Default: ``POLAR_PT``
   :Examples: ``--enc-type AZCW``

|factory::Encoder::p+type|

Description of the allowed values:

+--------------+---------------------------+
| Value        | Description               |
+==============+===========================+
| ``POLAR_PT`` | |enc-type_descr_polar_pt| |
+--------------+---------------------------+
| ``AZCW``     | |enc-type_descr_azcw|     |
+--------------+---------------------------+
| ``COSET``    | |enc-type_descr_coset|    |
+--------------+---------------------------+
| ``USER``     | |enc-type_descr_user|     |
+--------------+---------------------------+

.. |enc-type_descr_polar_pt| replace:: Select the pre-transformed Polar encoder.
   The :ref:`enc-polar_pt-enc-pt-path` argument is required.
.. |enc-type_descr_azcw| replace:: See the common :ref:`enc-common-enc-type`
   parameter.
.. |enc-type_descr_coset| replace:: See the common :ref:`enc-common-enc-type`
   parameter.
.. |enc-type_descr_user| replace:: See the common :ref:`enc-common-enc-type`
   parameter.

.. note:: Only **non-systematic encoding** is supported.

.. _enc-polar_pt-enc-pt-gen-method:

``--enc-pt-gen-method``
"""""""""""""""""""""""

   :Type: text
   :Allowed values: ``FILE``
   :Default: ``FILE``
   :Examples: ``--enc-pt-gen-method FILE``

|factory::Pretransform_generator::p+gen-method|

Description of the allowed values:

+----------+-------------------------------------------------------------------+
| Value    | Description                                                       |
+==========+===================================================================+
| ``FILE`` | Read the dynamic frozen bits from an external file, to use with   |
|          | the :ref:`enc-polar_pt-enc-pt-path` parameter.                    |
+----------+-------------------------------------------------------------------+

.. _enc-polar_pt-enc-pt-path:

``--enc-pt-path``
"""""""""""""""""

   :Type: text
   :Examples: ``--enc-pt-path example/path/to/the/right/file``

|factory::Pretransform_generator::p+path|

.. warning:: It is required to specify this argument with the ``POLAR_PT``
   encoder: there is no default file.

An |ASCII| file is expected, with one line per dynamic frozen bit. The first
value of a line is the position of the dynamic frozen bit in the codeword
(between :math:`0` and :math:`N-1`), the next values are the indices of the
information bits (between :math:`0` and :math:`K-1`) that are added together
(modulo 2) to compute it. For instance, with :math:`N = 16`, :math:`K = 11` and
the ``RM`` frozen bits (the frozen positions are ``0, 1, 2, 4, 8``):

.. code-block:: bash

   4 0
   8 0 2 3

Given the previous file, the bit at the position ``4`` is a copy of the first
information bit (at the position ``3``) and the bit at the position ``8`` is
the sum of the first, the third and the fourth information bits (at the
positions ``3``, ``6`` and ``7``).

.. note:: The positions given in the file have to be frozen positions (see the
   :ref:`enc-polar_pt-enc-fb-gen-method` parameter), otherwise they are ignored.
   The frozen bits that are not in the file are set to zero.

.. warning:: A dynamic frozen bit can only depend on information bits located
   *before* it in the codeword. This is not checked: if it is not the case, the
   decoder cannot compute the dynamic frozen bit and the frame is lost.

.. _enc-polar_pt-enc-fb-gen-method:

``--enc-fb-gen-method``
"""""""""""""""""""""""

   :Type: text
   :Allowed values: ``FILE`` ``RM`` ``5G``
   :Default: ``FILE``
   :Examples: ``--enc-fb-gen-method RM``

|factory::Frozenbits_generator::p+gen-method|

Description of the allowed values:

+----------+-------------------------------------------------------------------+
| Value    | Description                                                       |
+==========+===================================================================+
| ``FILE`` | Read the best channels from an external file, to use with the     |
|          | :ref:`enc-polar_pt-enc-fb-awgn-path` parameter.                   |
+----------+-------------------------------------------------------------------+
| ``RM``   | See the Polar :ref:`enc-polar-enc-fb-gen-method` parameter.       |
+----------+-------------------------------------------------------------------+
| ``5G``   | See the Polar :ref:`enc-polar-enc-fb-gen-method` parameter.       |
+----------+-------------------------------------------------------------------+

.. warning:: The ``GA``, ``TV`` and ``BEC`` methods are accepted by the command
   line but they cannot be used with this codec: the frozen bits are generated
   once, before the noise is known.

.. _enc-polar_pt-enc-fb-awgn-path:

``--enc-fb-awgn-path``
""""""""""""""""""""""

   :Type: path
   :Rights: read only
   :Examples: ``--enc-fb-awgn-path example/path/to/the/right/file``

|factory::Frozenbits_generator::p+awgn-path|

The file format is described in the Polar :ref:`enc-polar-enc-fb-awgn-path`
parameter.
