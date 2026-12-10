.. _pct-ldpc-puncturer-parameters:

|LDPC| Puncturer parameters
---------------------------

.. _pct-ldpc-pct-fra-size:

``--pct-fra-size, -N`` |image_required_argument|
""""""""""""""""""""""""""""""""""""""""""""""""

   :Type: integer
   :Examples: ``--pct-fra-size 912``

|factory::Puncturer::p+fra-size,N|

.. _pct-ldpc-pct-type:

``--pct-type``
""""""""""""""

   :Type: text
   :Allowed values: ``LDPC`` ``LDPC_5G`` ``NO``
   :Default: ``LDPC_5G``
   :Examples: ``--pct-type LDPC``

|factory::Puncturer::p+type|

Description of the allowed values:

+-------------+-------------------------+
| Value       | Description             |
+=============+=========================+
| ``NO``      | |pct-type_descr_no|     |
+-------------+-------------------------+
| ``LDPC``    | |pct-type_descr_ldpc|   |
+-------------+-------------------------+
| ``LDPC_5G`` | |pct-type_descr_ldpc5g| |
+-------------+-------------------------+

.. |pct-type_descr_no|     replace:: Disable the puncturer.
.. |pct-type_descr_ldpc|   replace:: Puncture the |LDPC| codeword according to
   the :ref:`pct-ldpc-pct-pattern` parameter.
.. |pct-type_descr_ldpc5g| replace:: Apply the 5G rate matching.

.. note:: The puncturer is automatically disabled (``NO``) when the frame size
   is equal to the codeword size.

.. _pct-ldpc-pct-pattern:

``--pct-pattern``
"""""""""""""""""

   :Type: binary vector
   :Examples: ``--pct-pattern "1,1,1,0"``

|factory::Puncturer_LDPC::p+pattern|

The number :math:`P` of values given in this pattern must be as
:math:`N_{cw} = P \times Z` where :math:`Z` is the number of bits represented by
a single value in the pattern.

This |LDPC| puncturer behavior is such as, for the above example, the first
three quarter bits are kept and the last quarter is removed from the frame.